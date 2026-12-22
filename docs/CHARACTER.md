# ZYGOTE REVERB — Carattere: convertitori d'epoca e gate

Funzioni della v0.5 che danno al riverbero un carattere preciso senza imitare un apparecchio. Codice:
`Source/DSP/Character/`, `Source/DSP/Dynamics/ReverbGate.h`. Le due sorgenti fisiche di IR (piastra e
stanza) sono in [CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md), il movimento della coda in
[FDN_THEORY.md](FDN_THEORY.md).

## 1. Principio

Si modella la **tecnica**, non il prodotto. I primi riverberi digitali suonavano in un certo modo perché i
loro convertitori avevano un clock lento, pochi bit con guadagno a scalini e filtri imperfetti: queste sono
cose misurabili, descritte nella letteratura, e qui sono tre controlli. Nessun algoritmo, preset, risposta o
nome di un apparecchio commerciale è stato analizzato o copiato.

## 2. Convertitori digitali d'epoca (*Vintage Digital*)

### 2.1 Dove stanno

Attorno ai nodi del riverbero, come nella macchina originale:

    ingresso del nodo Tail → [A/D + D/A, "Input"] → diffusori → FDN → [A/D + D/A, "Output"] → uscita
    prime riflessioni → [A/D + D/A, "Output"] → uscita

Il resto (dry, delay, chorus, convoluzione) non passa dai convertitori. Il ritardo della coppia (1,3 ms con clock 24 kHz, fino a
17,9 ms a 4 kHz) si toglie dal pre-delay: finché questo basta, la coda arriva quando arriverebbe senza. Spento e assestato, il
blocco non viene eseguito.

### 2.2 Clock proprio

Il clock gira a `R` Hz, senza rapporto con la frequenza dell'host: periodo `T = fs / R` campioni host. Non si
decima il segnale dell'host (darebbe ribaltamenti rispetto alla *sua* griglia): si legge il segnale agli
istanti del clock.

1. **Campionatore.** `x_k = Σ_j x[j] g P(g (j − t_k))`, con `P` un sinc di 16 attraversamenti per lato in una
   finestra di Kaiser (β = 6,755, −70 dB) e `g = 2 f_c / fs`. Filtro antialias e campionamento frazionario sono
   la stessa operazione: l'unico ribaltamento è quello che il filtro lascia passare rispetto a `R`.
2. **Quantizzatore** (§2.3).
3. **Ricostruzione** dagli `x_k` alla frequenza dell'host con lo stesso nucleo, scritta nel dominio
   dell'indice del clock: il ritardo è costante *in periodi di clock*, quindi un clock che si muove non
   spezza mai il segnale.

`f_c = (0,46 + 0,34·Aliasing)·R` per il campionatore. A 0 % i filtri si fermano prima di metà clock; oltre
circa 12 % lasciano passare componenti che si ribaltano in ingresso e immagini in uscita. Il convertitore
d'ingresso della rete ricostruisce pulito (le immagini nascerebbero due volte); quelli d'uscita lasciano
uscire anche le immagini.

I coefficienti sono tenuti in 64 (campionatore) e 128 (ricostruttore) fasi, calcolate alla prima lettura e
interpolate linearmente (errore sotto −80 dB). Mentre clock o taglio scorrono si calcolano a ogni campione. Il
nucleo vettoriale `tapPair` legge due segnali con i coefficienti `a + t (b − a)` e dà gli stessi bit con SSE2,
AVX2 e codice scalare.

### 2.3 Quantizzatore con guadagno a scalini

I convertitori dell'epoca avevano 10–12 bit di mantissa e un amplificatore a scalini davanti. Il modello:

- fondo scala `2^e` = la più piccola potenza di due che contiene il picco stereo; attacco immediato, rilascio
  dell'inviluppo in 10 ms; il fondo scala minimo è 2⁻⁸ (−48 dBFS);
- passo `2^(e + 1 − bit)`, arrotondamento al più vicino; nell'ultimo fondo scala troncamento verso lo zero.

La grana segue così il livello della coda (come nell'originale) invece di essere un fruscio costante, e sotto
l'ultimo scalino la coda finisce in **silenzio esatto**. L'arrotondamento può ingrandire un campione (0,51 passi diventano 1): in un
anello di effetti un residuo resterebbe acceso per sempre. Col troncamento nulla cresce mai, e il residuo si spegne.

### 2.4 Clock modulabile

Il clock è un parametro continuo e un bersaglio della matrice di modulazione. Il valore raggiunge il
convertitore attraverso due livellamenti in serie da 15 ms: la velocità del clock non ha mai spigoli. Con uno
solo un salto 14 → 40 kHz lasciava −53 dB sopra 6 kHz; con due è sotto la soglia del test.

### 2.5 Limite di guadagno

Per l'analisi di stabilità del grafo ([ROUTING.md](ROUTING.md)) serve un limite alla norma L2 della coppia:
1,001 con i filtri sotto metà clock; √2 quando due copie dello spettro possono sommarsi in un verso
(convertitore d'ingresso), 2 quando possono farlo in entrambi (uscita); il tutto per `1 + 2^(2 − bit)` del
quantizzatore (mezzo passo contro un picco che riempie almeno metà del fondo scala). Entra nel limite dei nodi Early e Tail solo quando la funzione è accesa.

### 2.6 Misure (48 kHz)

| Grandezza | Valore |
|---|---|
| Risposta fino a 9,5 kHz con clock 24 kHz, Aliasing 0 % | 0,00 dB |
| Ribaltamento con Aliasing 0 % | sotto −75 dB da 0,52 volte il clock in su (subito oltre la metà di meno: −57 dB a 12,1 kHz con clock 24 kHz) |
| Rapporto segnale/quantizzazione, 16 bit | circa 88 dB |
| 12 bit, dal fondo scala a −40 dBFS | 73 → 62 dB |
| 8 bit, dal fondo scala a −40 dBFS | 50 → 38 dB |
| Ritardo della coppia (24 kHz, 25 %), tolto dal pre-delay | 60,7 campioni |
| CPU per convertitore | 0,21–0,33 % di un core |

Test: `Tests/Unit/CharacterTests.cpp` (banda, ribaltamento, grana e silenzio finale a 44,1/48/96 kHz; salti e
sweep del clock senza click; latenza e limite di guadagno), `KernelTests.cpp` (nucleo vettoriale).

## 3. Gate (*gated reverb*)

`ReverbGate` agisce sul bus wet dopo tagli, damping ed EQ d'uscita, prima di ducking e larghezza. La **chiave** è il picco dell'ingresso (il suono
classico: ogni colpo apre) oppure il wet stesso.

- Aperto finché la chiave supera la soglia e per il tempo di *Hold* dopo; poi si chiude verso −80 dB con
  costante di tempo *Release*. L'apertura dura 0,5 ms: abbastanza corta da non perdere l'attacco, abbastanza
  lunga da non fare click.
- Spento e assestato è trasparente al bit.
- Il pannello SHAPE disegna la curva di decadimento con il gate applicato e segna l'istante di chiusura. Con la
  chiave *Wet* l'istante si calcola dalla curva stessa.

Test: il wet resta aperto durante l'hold ed è sotto di 60 dB dopo la chiusura.
