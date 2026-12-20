# ZYGOTE REVERB — Rapporto di validazione (v0.3.0)

Misure eseguite sul motore reale con il protocollo di [MEASUREMENTS.md](MEASUREMENTS.md):
`zygote_reverb_render` produce le risposte all'impulso (48 kHz, dry escluso, pre-delay 0, modulazione 0
per le misure di decadimento), `Research/Python/validate_models.py` le misura con l'harness `zr`
(verificato contro decadimenti analitici). Dati grezzi: `Research/Reports/generated/validation.json`
(rigenerabile). Nessun confronto con prodotti commerciali è incluso: non ne sono stati misurati. Le sezioni
2–4 sono le misure della v0.1.0 (il motore algoritmico non è cambiato); la §1 e la §6 sono della v0.2.0.

## 1. Costo CPU

`zygote_reverb_perf`, percentuale del tempo reale di un core (stereo, blocchi di 512 campioni, 20 s di
rumore), build Release MSVC, macchina di sviluppo **condivisa con altri carichi** (altre compilazioni in
parallelo). Stima robusta: tempo di ogni blocco, mediana su tutti i cicli di 4096 campioni per ogni
posizione nel ciclo, media delle mediane. Anche così due esecuzioni complete differiscono fino al ~30–50 %
in alcune celle (frequenza della CPU e carico di fondo sostenuto): la tabella riporta, per cella, la più
bassa di due esecuzioni. I valori vanno letti come ordine di grandezza su questa macchina.

| Configurazione | 44,1 kHz | 48 kHz | 96 kHz | 192 kHz |
|---|---|---|---|---|
| Hall, 16 linee (default) | 2,41 % | 2,66 % | 5,31 % | 10,69 % |
| Cathedral, 32 linee, 8 s | 3,92 % | 4,23 % | 8,34 % | 16,68 % |
| Plate (32 linee per la regola di Schroeder) | 3,75 % | 4,12 % | 12,55 % | 17,23 % |
| Routing Experimental, sette nodi algoritmici (chorus 8 voci) | 3,89 % | 4,16 % | 8,45 % | 17,02 % |

Storia: in v0.1 una prima misura dava 5,35 % (Hall, 44,1 kHz) per le funzioni trigonometriche degli LFO
calcolate a ogni campione; gli LFO a frequenza di controllo (`ControlRateLfo`) e lo smoothing delle
mandate saltato quando fermo l'hanno portata a 3,19 %. In v0.2 `setSettings()` (chiamata una volta per
blocco dell'host) ricalcolava a ogni chiamata il guadagno d'anello massimo dell'FDN su una griglia di
frequenze: 78 µs per blocco, ora in cache (0,9 µs) — rilevante soprattutto con blocchi piccoli. Il costo
del nodo CONV è in §6.

## 2. Decadimento a banda piatta, struttura e stereo

Decadimento uguale su tutte le bande (rapporti basse/alte = 1), dimensioni 25/50/75 %, T60 richiesti
0,6/2/5 s. "Linee" è il numero effettivo (la regola di Schroeder lo alza a 32 quando serve). NED ≥ 0,9:
primo istante con densità d'eco normalizzata ≥ 0,9. IACC: massimo della correlazione L/R entro ±1 ms.

| Modello | Dim. | T60 richiesto | Linee | T30 | errore | EDT | C80 | D50 | NED ≥ 0,9 | IACC early | IACC late |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Room | 25 % | 0.6 s | 16 | 0.608 s | +1.4 % | 0.52 s | +10.4 dB | 0.83 | 42 ms | 0.50 | 0.07 |
| Room | 25 % | 2.0 s | 32 | 1.999 s | -0.0 % | 1.87 s | +3.6 dB | 0.62 | 35 ms | 0.53 | 0.05 |
| Room | 25 % | 5.0 s | 32 | 4.995 s | -0.1 % | 4.92 s | -0.6 dB | 0.42 | 41 ms | 0.57 | 0.03 |
| Room | 50 % | 0.6 s | 16 | 0.608 s | +1.4 % | 0.52 s | +10.0 dB | 0.82 | 56 ms | 0.45 | 0.06 |
| Room | 50 % | 2.0 s | 16 | 1.995 s | -0.2 % | 2.00 s | +1.2 dB | 0.47 | 55 ms | 0.38 | 0.04 |
| Room | 50 % | 5.0 s | 32 | 5.020 s | +0.4 % | 4.90 s | -1.2 dB | 0.38 | 44 ms | 0.48 | 0.03 |
| Room | 75 % | 0.6 s | 16 | 0.596 s | -0.7 % | 0.40 s | +11.3 dB | 0.87 | 41 ms | 0.53 | 0.07 |
| Room | 75 % | 2.0 s | 16 | 2.003 s | +0.1 % | 1.85 s | +2.6 dB | 0.57 | 39 ms | 0.47 | 0.05 |
| Room | 75 % | 5.0 s | 32 | 5.009 s | +0.2 % | 4.83 s | +0.2 dB | 0.47 | 46 ms | 0.53 | 0.04 |
| Chamber | 25 % | 0.6 s | 16 | 0.606 s | +1.0 % | 0.64 s | +8.0 dB | 0.74 | 54 ms | 0.42 | 0.05 |
| Chamber | 25 % | 2.0 s | 16 | 1.993 s | -0.3 % | 2.03 s | -0.2 dB | 0.38 | 53 ms | 0.35 | 0.04 |
| Chamber | 25 % | 5.0 s | 32 | 5.009 s | +0.2 % | 5.01 s | -2.9 dB | 0.28 | 51 ms | 0.43 | 0.03 |
| Chamber | 50 % | 0.6 s | 16 | 0.613 s | +2.2 % | 0.43 s | +10.6 dB | 0.85 | 70 ms | 0.60 | 0.05 |
| Chamber | 50 % | 2.0 s | 16 | 2.002 s | +0.1 % | 1.92 s | +2.4 dB | 0.56 | 71 ms | 0.56 | 0.03 |
| Chamber | 50 % | 5.0 s | 32 | 5.000 s | -0.0 % | 4.88 s | +0.1 dB | 0.47 | 56 ms | 0.60 | 0.02 |
| Chamber | 75 % | 0.6 s | 16 | 0.616 s | +2.6 % | 0.45 s | +9.8 dB | 0.83 | 78 ms | 0.52 | 0.03 |
| Chamber | 75 % | 2.0 s | 16 | 1.994 s | -0.3 % | 1.91 s | +2.0 dB | 0.54 | 79 ms | 0.50 | 0.02 |
| Chamber | 75 % | 5.0 s | 32 | 5.005 s | +0.1 % | 4.81 s | -0.1 dB | 0.46 | 74 ms | 0.53 | 0.03 |
| Hall | 25 % | 0.6 s | 16 | 0.639 s | +6.4 % | 0.75 s | +7.1 dB | 0.71 | 94 ms | 0.59 | 0.04 |
| Hall | 25 % | 2.0 s | 16 | 1.997 s | -0.1 % | 2.13 s | +0.5 dB | 0.45 | 92 ms | 0.58 | 0.03 |
| Hall | 25 % | 5.0 s | 16 | 4.994 s | -0.1 % | 5.04 s | -3.9 dB | 0.25 | 91 ms | 0.58 | 0.02 |
| Hall | 50 % | 0.6 s | 16 | 0.658 s | +9.6 % | 0.83 s | +6.5 dB | 0.67 | 128 ms | 0.65 | 0.05 |
| Hall | 50 % | 2.0 s | 16 | 2.000 s | -0.0 % | 2.23 s | +0.5 dB | 0.43 | 130 ms | 0.65 | 0.02 |
| Hall | 50 % | 5.0 s | 16 | 5.008 s | +0.2 % | 5.09 s | -3.7 dB | 0.24 | 131 ms | 0.65 | 0.01 |
| Hall | 75 % | 0.6 s | 16 | 0.682 s | +13.7 % | 1.04 s | +4.8 dB | 0.56 | 177 ms | 0.75 | 0.09 |
| Hall | 75 % | 2.0 s | 16 | 1.996 s | -0.2 % | 2.44 s | -0.5 dB | 0.35 | 174 ms | 0.75 | 0.03 |
| Hall | 75 % | 5.0 s | 16 | 5.000 s | -0.0 % | 5.21 s | -4.6 dB | 0.19 | 173 ms | 0.75 | 0.02 |
| Cathedral | 25 % | 0.6 s | 16 | 0.698 s | +16.3 % | 1.48 s | +4.4 dB | 0.65 | 177 ms | 0.81 | 0.32 |
| Cathedral | 25 % | 2.0 s | 16 | 2.002 s | +0.1 % | 2.55 s | -0.1 dB | 0.44 | 177 ms | 0.81 | 0.10 |
| Cathedral | 25 % | 5.0 s | 16 | 4.997 s | -0.1 % | 5.25 s | -4.0 dB | 0.25 | 179 ms | 0.81 | 0.04 |
| Cathedral | 50 % | 0.6 s | 16 | 0.784 s | +30.6 % | 1.56 s | +6.9 dB | 0.65 | 186 ms | 0.82 | 0.49 |
| Cathedral | 50 % | 2.0 s | 16 | 2.017 s | +0.9 % | 2.93 s | +2.2 dB | 0.49 | 203 ms | 0.82 | 0.13 |
| Cathedral | 50 % | 5.0 s | 16 | 5.001 s | +0.0 % | 5.41 s | -1.9 dB | 0.31 | 203 ms | 0.82 | 0.05 |
| Cathedral | 75 % | 0.6 s | 16 | 1.003 s | +67.1 % | 1.31 s | +9.4 dB | 0.71 | 263 ms | 0.83 | 0.20 |
| Cathedral | 75 % | 2.0 s | 16 | 2.004 s | +0.2 % | 3.73 s | +2.3 dB | 0.50 | 288 ms | 0.83 | 0.03 |
| Cathedral | 75 % | 5.0 s | 16 | 5.003 s | +0.1 % | 5.77 s | -2.3 dB | 0.29 | 285 ms | 0.83 | 0.01 |
| Plate | 25 % | 0.6 s | 16 | 0.600 s | +0.1 % | 0.64 s | +5.3 dB | 0.55 | 8 ms | 0.05 | 0.07 |
| Plate | 25 % | 2.0 s | 32 | 2.009 s | +0.4 % | 2.02 s | -2.5 dB | 0.21 | 9 ms | 0.05 | 0.03 |
| Plate | 25 % | 5.0 s | 32 | 5.001 s | +0.0 % | 5.01 s | -7.3 dB | 0.08 | 7 ms | 0.06 | 0.03 |
| Plate | 50 % | 0.6 s | 16 | 0.601 s | +0.1 % | 0.67 s | +4.7 dB | 0.48 | 10 ms | 0.05 | 0.05 |
| Plate | 50 % | 2.0 s | 32 | 2.003 s | +0.2 % | 2.02 s | -2.8 dB | 0.20 | 12 ms | 0.06 | 0.04 |
| Plate | 50 % | 5.0 s | 32 | 5.002 s | +0.0 % | 5.02 s | -7.4 dB | 0.08 | 7 ms | 0.04 | 0.03 |
| Plate | 75 % | 0.6 s | 16 | 0.601 s | +0.2 % | 0.69 s | +3.9 dB | 0.44 | 12 ms | 0.05 | 0.04 |
| Plate | 75 % | 2.0 s | 16 | 2.005 s | +0.2 % | 2.03 s | -3.3 dB | 0.17 | 12 ms | 0.05 | 0.04 |
| Plate | 75 % | 5.0 s | 32 | 5.008 s | +0.2 % | 5.04 s | -7.7 dB | 0.07 | 21 ms | 0.05 | 0.02 |
| Ambience | 25 % | 0.6 s | 16 | 0.603 s | +0.4 % | 0.54 s | +9.4 dB | 0.79 | 30 ms | 0.36 | 0.06 |
| Ambience | 25 % | 2.0 s | 32 | 2.002 s | +0.1 % | 1.91 s | +2.0 dB | 0.52 | 24 ms | 0.39 | 0.08 |
| Ambience | 25 % | 5.0 s | 32 | 5.007 s | +0.1 % | 4.90 s | -0.5 dB | 0.43 | 59 ms | 0.50 | 0.04 |
| Ambience | 50 % | 0.6 s | 16 | 0.601 s | +0.1 % | 0.46 s | +10.7 dB | 0.84 | 43 ms | 0.44 | 0.08 |
| Ambience | 50 % | 2.0 s | 32 | 2.001 s | +0.0 % | 1.87 s | +3.4 dB | 0.61 | 27 ms | 0.44 | 0.07 |
| Ambience | 50 % | 5.0 s | 32 | 5.005 s | +0.1 % | 4.88 s | +0.8 dB | 0.50 | 51 ms | 0.51 | 0.04 |
| Ambience | 75 % | 0.6 s | 16 | 0.599 s | -0.1 % | 0.41 s | +11.2 dB | 0.86 | 43 ms | 0.49 | 0.08 |
| Ambience | 75 % | 2.0 s | 32 | 2.001 s | +0.1 % | 1.78 s | +4.1 dB | 0.66 | 40 ms | 0.52 | 0.06 |
| Ambience | 75 % | 5.0 s | 32 | 5.009 s | +0.2 % | 4.85 s | +0.8 dB | 0.50 | 48 ms | 0.55 | 0.04 |

## 3. Decadimento dipendente dalla frequenza

T60 medio 2 s, crossover 250 Hz e 4 kHz, T30 misurato per ottava. Obiettivi: Hall 4 s sotto 250 Hz e
1 s sopra 4 kHz; Room 3 s e 0,8 s; Plate 2 s e 1,6 s.

| Modello | Basse ×, alte × | 125 Hz | 250 Hz | 500 Hz | 1000 Hz | 2000 Hz | 4000 Hz | 8000 Hz |
|---|---|---|---|---|---|---|---|---|
| Hall | 2.0×, 0.5× | 3.80 s | 2.72 s | 2.12 s | 2.01 s | 1.87 s | 1.41 s | 1.05 s |
| Room | 1.5×, 0.4× | 2.89 s | 2.50 s | 2.05 s | 1.97 s | 1.82 s | 1.30 s | 0.84 s |
| Plate | 1.0×, 0.8× | 2.07 s | 2.00 s | 2.01 s | 1.99 s | 1.95 s | 1.78 s | 1.63 s |

## 4. Lettura dei risultati

- **Precisione del decadimento**: per T60 di 2 e 5 s il T30 misurato è entro ±1 % del valore richiesto
  in tutti i 36 casi (JND ISO 3382: 5 %). Al centro delle bande lontane dai crossover anche il
  decadimento per banda resta entro circa il 5 % (Hall 125 Hz −5 %, 8 kHz +5 %; Room 125 Hz −3,7 %,
  8 kHz +5 %; Plate 8 kHz +1,9 %); vicino ai crossover la transizione è graduale (shelf monotoni).
- **Decadimenti brevi in spazi grandi**: con T60 0,6 s, Hall e Cathedral misurano T30 più lunghi
  (fino a 1,0 s per Cathedral al 75 %): le riflessioni iniziali di una stanza grande (finestra fino a
  150 ms) dominano i primi 35 dB della curva d'energia. È una combinazione fisicamente incoerente
  (una cattedrale non decade in 0,6 s); il decadimento della sola coda resta quello richiesto.
- **EDT**: nei modelli Hall e Cathedral l'EDT supera il T60 (es. Cathedral 75 % a 2 s: EDT 3,7 s)
  perché la coda inizia dopo il tempo di mixing e l'energia "cresce" prima di decadere: il riverbero
  percepito durante la musica (primi ~15 dB, Griesinger) risulta più lungo del T60 impostato. Room,
  Chamber, Plate e Ambience hanno EDT vicino al T60. Da affinare (offset della coda, diffusione).
- **Densità**: Plate raggiunge una densità d'eco normalizzata di 0,9 in 7–21 ms (come progettato),
  Room/Ambience in 24–59 ms, Chamber in 51–79 ms, Hall in 91–177 ms, Cathedral in 177–288 ms. Per le
  sale la crescita è più lenta del tempo di mixing percettivo di Lindau (es. Hall 50 %: ~70 ms):
  margine di miglioramento con più diffusione iniziale (velvet noise, roadmap).
- **Stereo**: la coda tardiva è fortemente scorrelata (IACC 0,01–0,09 nella maggior parte dei casi)
  grazie alle uscite ortogonali della rete; le riflessioni iniziali delle sale grandi sono invece molto
  correlate (IACC early 0,58–0,83) perché due microfoni distanziati al massimo 1 m ricevono riflessioni
  quasi simultanee da pareti lontane. È un limite noto del modello attuale (roadmap: spaziatura legata
  alla dimensione o ricevitori direzionali). Plate non ha riflessioni discrete (IACC ≈ 0,05 da subito).

## 5. Test automatici

**Stato alla release v0.3.0:** 102 voci CTest superate — 90 casi Catch2 della libreria DSP, 9 casi
d'integrazione del plug-in, 3 casi di hosting VST3 reale. Rispetto alla v0.2 si aggiungono: bande SVF
contro i biquad RBJ, EQ parametrico (bypass esatto, crossfade, modi stereo, guadagno massimo), EQ
grafico (accuratezza di tutte le configurazioni 10/15/31 bande a 44,1–192 kHz), decay EQ (progetto per
linea e T30 renderizzato in banda stretta), feedback EQ (limite del feedback dal picco del loop),
controlli intelligenti (trasparenza a zero, ducking durante e dopo l'ingresso, destinazione "late",
chiave sidechain e ripiego, guardia su click e suoni sostenuti, de-esser su sibilanti e voce, tamer dei
medio-bassi, modulation EQ, motore senza allocazioni con tutto attivo), analisi della coda (casi
sintetici, falsi positivi, somma delle energie, frequenze di campionamento), layout dei bus con
sidechain e ducking da sidechain attraverso il processore, analisi di una regolazione renderizzata con
il thread di lavoro, rendering di tutti i **250** preset, hosting VST3 con il bus sidechain attivo.

**Stato alla release v0.2.0:**

79 voci CTest superate: 69 casi Catch2 della libreria DSP (circa 6 milioni di asserzioni) — fondamenta
DSP, FDN (precisione del T60, contrattività, stabilità con parametri casuali, freeze), riflessioni e
diffusione, delay/ping-pong/chorus/flanger, motore e grafo (invarianza al blocco, analisi di stabilità,
Cycle Guard, assenza di allocazioni), modelli d'algoritmo, parametri, e dalla v0.2 convoluzione (piano
delle partizioni, esattezza contro convoluzione diretta, latenza zero, true stereo, cambio di IR, reset,
assenza di allocazioni, IR lunghe e taglio alla capacità), strumenti IR (ricampionamento, elaborazione,
analisi, IR sintetiche) e nodo CONV (bound di guadagno, accordo ibrido, ciclo di vita); 7 casi
d'integrazione del plug-in (parametri, stato, layout e bypass, libreria di preset, rendering di tutti i
201 preset con l'IR costruita, IR incorporata attraverso il processore, file WAV/stato/ricampionamento/
cattura); 3 casi di hosting VST3 reale.

## 6. Convoluzione e modalità ibrida (v0.2.0)

`Research/Python/validate_convolution.py` con `zygote_reverb_render --ir` (48 kHz).

**Esattezza e latenza.** IR stereo casuale di 1,5 s scritta in WAV e resa dal nodo CONV (impulso
unitario, solo wet) contro l'IR dopo l'elaborazione del plug-in: errore massimo 8,8·10⁻⁹ (−135 dB
rispetto al picco), primo campione d'uscita al campione 0 (latenza zero), uscita dopo l'IR 1,1·10⁻¹¹.
Nei test unitari, con ingressi casuali, l'errore contro la convoluzione diretta resta sotto 2·10⁻⁵ per IR
da 50 a 20 000 tap; true stereo, cambio di IR e reset sono verificati campione per campione.

**Ibrido contro convoluzione completa** (split 80 ms, IR incorporate naturali; "energia tardiva" =
energia per ottava dopo 100 ms, ibrido meno convoluzione):

| IR | T30 conv / ibrido | EDT conv / ibrido | T30 125 Hz | T30 1 kHz | T30 8 kHz | energia tardiva Δ 125 / 1k / 8k |
|---|---|---|---|---|---|---|
| Velvet Room | 0,69 / 0,69 s | 0,58 / 0,47 s | 0,85 / 0,83 s | 0,83 / 0,82 s | 0,51 / 0,51 s | −0,88 / +0,50 / −0,42 dB |
| Velvet Hall | 2,35 / 2,36 s | 1,74 / 1,57 s | 3,31 / 3,07 s | 2,57 / 2,54 s | 1,45 / 1,41 s | −0,28 / −0,08 / −0,27 dB |
| Velvet Cathedral | 5,49 / 5,46 s | 3,87 / 3,72 s | 6,90 / 7,02 s | 5,97 / 5,99 s | 3,12 / 2,98 s | −0,18 / −0,11 / −0,18 dB |
| Velvet Plate | 1,79 / 1,74 s | 1,76 / 1,40 s | 2,00 / 1,97 s | 2,02 / 2,00 s | 1,70 / 1,54 s | −0,29 / −0,12 / −0,31 dB |
| Dark Velvet Chamber | 1,55 / 1,46 s | 1,00 / 0,86 s | 1,91 / 1,84 s | 1,59 / 1,57 s | 0,66 / 0,75 s | +0,32 / −0,13 / +0,30 dB |

![EDC convoluzione contro ibrido](images/conv_hybrid_edc.png)

Lettura: T30 a banda larga entro lo 0…6 %, T30 d'ottava entro ~10 % (Velvet Hall 125 Hz −7 %, Dark
Chamber 8 kHz +14 %), energia tardiva entro ±0,9 dB. **L'EDT dell'ibrido è più corto dell'8…20 %**:
l'FDN della coda impiega un giro delle sue linee (20…65 ms) per arrivare a piena densità, quindi
l'energia intorno allo split cala leggermente (limite dichiarato, in roadmap).

**CPU del nodo CONV** (solo CONV nel grafo, IR di rumore decrescente, stesso metodo e stesse avvertenze
della §1, più bassa di due esecuzioni):

| IR | 44,1 kHz | 48 kHz | 96 kHz | 192 kHz |
|---|---|---|---|---|
| 0,5 s stereo | 2,06 % | 2,24 % | 4,60 % | 9,80 % |
| 2 s stereo | 2,22 % | 2,43 % | 5,45 % | 13,10 % |
| 5 s stereo | 2,71 % | 2,90 % | 7,10 % | 19,64 % |
| 10 s stereo | 3,09 % | 3,47 % | 9,71 % | 30,48 % |
| 10 s true stereo | 4,91 % | 5,54 % | 16,31 % | 53,19 % |
| Ibrido (80 ms di un'IR di 5 s + coda) | 3,54 % | 3,84 % | 8,06 % | 17,36 % |

Il costo del prodotto-accumulo per campione è proporzionale a N/B (numero di partizioni del segmento
più grande): a 192 kHz un'IR di 10 s true stereo ha 467 partizioni × 4 percorsi. Un quinto segmento con
blocchi più grandi (es. 32 768 da 65 536 tap) lo ridurrebbe di circa 8 volte: in roadmap.

**Picchi per blocco** (IR stereo di 10 s, 48 kHz; esecuzione con la macchina quieta; "posizione
peggiore" = mediana su tutti i cicli di 4096 campioni del blocco più pesante del ciclo):

| Blocco | media | posizione peggiore (mediana) | 99,9 % | massimo (con rumore del sistema) |
|---|---|---|---|---|
| 32 (0,67 ms) | 25 µs (4 %) | 98 µs (15 %) | 171 µs | 370 µs |
| 64 (1,33 ms) | 47 µs (4 %) | 104 µs (8 %) | 121 µs | 174 µs |
| 512 (10,67 ms) | 373 µs (3 %) | 406 µs (4 %) | 598 µs | 600 µs |

Prima della distribuzione delle FFT dei confini (v0.2 in sviluppo) il blocco da 64 campioni che conteneva
la fine di un periodo di 4096 campioni costava 450…630 µs contro una media di ~200 µs: le due FFT
d'ingresso e le due IFFT d'uscita da 8192 punti (78 µs l'una) cadevano nello stesso campione. Ora sono
in istanti separati del periodo e il carico del ciclo è quasi piatto. Con carico di fondo pesante i
massimi grezzi arrivano a decine di millisecondi: sono preemption del sistema operativo, non lavoro del
plug-in (la mediana per posizione non si muove).

## 7. Sistema EQ e controlli intelligenti (v0.3.0)

### 7.1 Costo CPU

`zygote_reverb_perf --eq-smart`, stessa metodologia del §1, eseguito mentre un'altra sessione compilava
in parallelo sulla stessa macchina: i valori assoluti sono più alti di quelli del §1 (Hall di default
2,4 % nel §1, ~3–4 % qui). Contano le differenze dentro la stessa esecuzione.

| Configurazione | 44,1 kHz | 48 kHz | 96 kHz | 192 kHz |
|---|---|---|---|---|
| Hall, 16 linee (default) | 3,26 % | 3,06 % | 6,22 % | 12,76 % |
| + EQ parametrici (tutte le bande di ogni posizione attiva) | 4,31 % | 5,13 % | 9,68 % | 18,85 % |
| + entrambi gli EQ grafici a 31 bande | 5,66 % | 6,25 % | 11,92 % | 23,46 % |
| + decay EQ (10 ottave + 2 bande, 16 linee) | 6,95 % | 7,63 % | 15,91 % | 31,74 % |
| + tutti i controlli intelligenti | 3,57 % | 3,63 % | 7,36 % | 15,02 % |
| + tutto il sistema EQ e i controlli intelligenti | 11,97 % | 13,24 % | 27,24 % | 60,97 % |
| Routing Experimental, sette nodi algoritmici | 6,13 % | 7,40 % | 14,58 % | 29,62 % |
| Routing Experimental + tutto il sistema EQ e i controlli | 19,41 % | 21,16 % | 43,03 % | 80,82 % |

Lettura: il caso peggiore (ogni banda di ogni EQ accesa, due EQ grafici a 31 bande, decay EQ completo,
ogni stadio intelligente) aggiunge circa 9 punti percentuali di un core a 44,1 kHz; la voce più cara è
il decay EQ (fino a 12 stadi SVF in più per ciascuna delle 16 linee), poi gli EQ grafici. Gli stadi
spenti non costano nulla di misurabile: confronto A/B alternato tra il binario della v0.2.0 e quello
della v0.3.0 (Hall di default, quattro esecuzioni ciascuno, stesso carico), medie 3,25 % contro 3,33 %
a 44,1 kHz, 3,18 % contro 3,65 % a 48 kHz, 6,69 % contro 7,31 % a 96 kHz, 13,45 % contro 14,33 % a
192 kHz, differenze inferiori alla dispersione tra esecuzioni (fino a ±25 %). Ottimizzazioni previste:
SIMD tra le linee dell'FDN, biquad per gli stadi statici del decay EQ, salto delle bande a guadagno
trascurabile.

### 7.2 Accuratezza

| Grandezza | Risultato | Fonte |
|---|---|---|
| Bande SVF contro biquad RBJ | scarto della risposta complessa < 1e−6 per tutti i tipi | `EqTests` |
| EQ grafico, ±12 dB (10/15/31 bande, 44,1–192 kHz) | < 1,0 dB ai centri, < 1,25 dB tra i centri | `EqTests` |
| EQ grafico, ±18 dB | 1,1–1,3 dB ai centri, 2,7–3,3 dB tra i centri (limite strutturale) | misura di progetto, [EQ.md](EQ.md) §3 |
| Decay EQ, progetto per linea | entro il 3 % del T60 richiesto ai centri delle bande | `FdnTests` |
| Decay EQ, T30 renderizzato in banda stretta (Q 10) | entro il 10–15 % | `FdnTests` |
| Feedback EQ | guadagno di picco del loop ≤ 0,98 con qualunque boost; senza boost limite invariato | `TimeEffectsTests` |
| Modulation EQ, flanger a Low Depth 100 % | identico alla v0.2 campione per campione | `SmartTests`, test delle notch del pettine |
| Modulation EQ, chorus | bande dello split che sommano in modulo piatto (Linkwitz-Riley) | `SmartTests` |
| Analisi della coda (casi noti) | vedi [SMART.md](SMART.md) §6.5: 1234,2 Hz e T60 3,88 s su 1234 Hz / 4 s, nessun falso positivo | `TailAnalysisTests` |

### 7.3 Comportamento dei controlli intelligenti

Verificati dai test: trasparenza esatta con quantità a zero; ducking che riduce il wet durante
l'ingresso e lo rilascia dopo il release; con destinazione "late" le prime riflessioni non si abbassano;
chiave sidechain efficace (oltre 12 dB di differenza tra chiave forte e muta, con ingresso mono e
stereo) e ripiego sull'ingresso segnalato quando il sidechain manca; guardia dei transienti attiva sui
click e mai su un seno stabile; de-esser attivo sulle sibilanti (riduzione oltre 5 dB sopra 8 kHz) e
non su un tono vocale dopo il suo attacco; nessuna allocazione con tutti gli stadi attivi.

