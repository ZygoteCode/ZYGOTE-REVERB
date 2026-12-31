# ZYGOTE REVERB — Motore di convoluzione e modalità ibrida

Stato: **implementato** nella v0.2; partizioni lunghe, molla, morphing e aggancio ibrido nella v0.4; aggancio senza calo, piastra e stanza da leggi fisiche, analisi senza rumore di fondo e accordo del riverbero all'IR nella v0.5. Codice: `Source/DSP/Convolution/` (`ConvolutionKernel`,
`ConvolutionEngine`, `ConvolutionNode`, `IrTools`, `SyntheticIr`) e, lato plug-in,
`Source/Plugin/ConvolutionManager.*`, `Source/GUI/ConvolutionPanel.*`, `Source/GUI/IrDisplay.*`.
Test: `Tests/Unit/ConvolutionTests.cpp`, `IrToolsTests.cpp`, `ConvolutionNodeTests.cpp`, i casi
"convolution" di `EngineTests.cpp` e `Tests/Integration/PluginTests.cpp`. Misure: §12 e
[VALIDATION.md](VALIDATION.md) §6. Le scelte derivano dalla ricerca ([RESEARCH.md](RESEARCH.md), note
"convolution_ir_hybrid").

## 1. Perché un motore proprio

`juce::dsp::Convolution` gestisce al massimo due canali senza termini incrociati (niente true stereo),
usa una sola coda uniforme e soglie fisse di trim/normalizzazione. Il motore di ZYGOTE REVERB riprende il
suo schema di caricamento (costruzione in background, scambio senza lock, crossfade di 50 ms, memoria
liberata fuori dal thread audio) con partizionamento non uniforme a latenza zero, true stereo e una
libreria DSP indipendente da JUCE (testabile senza host).

## 2. FFT reale

`RealFft` calcola la DFT di N campioni reali con una FFT complessa di N/2 punti più un passo di
separazione: `z[k] = x[2k] + i x[2k+1]`, `Z = FFT(z)`, `E[k] = (Z[k] + Z*[N/2−k])/2`,
`O[k] = (Z[k] − Z*[N/2−k])/(2i)`, `X[k] = E[k] + W^k O[k]`, `W = e^{−2πi/N}`, k = 0 … N/2. L'inversa
include il fattore 1/N. Dimensioni fino a 2^21 punti reali. Dalla v0.4 gli stadi radice-2 sono eseguiti
a coppie (radice 4) con i kernel SSE2/AVX2, e `SlicedRealFft` calcola la stessa trasformata a pezzi
(caricamento, passate, separazione), con risultato identico bit per bit.

## 3. Piano delle partizioni (`ConvolutionPlan`)

| Parte | Blocco B | Tap coperti | Lavoro |
|---|---|---|---|
| testa | — | [0, 64) | FIR in forma diretta |
| segmento 0 | 64 | [64, 1024) | 15 partizioni, calcolate al confine del blocco |
| segmento 1 | 512 | [1024, 8192) | 14 partizioni, lavoro distribuito sul periodo |
| segmento 2 | 4096 | [8192, 2L) | 2–14 partizioni, distribuito |
| segmento 3 (v0.4) | L | [2L, N) | (N − 2L)/L partizioni, distribuito, FFT a pezzi |

L = 8192 fino a 50 kHz, 16 384 fino a 100 kHz, 32 768 oltre. Ogni segmento è un overlap-save uniforme con
linea di ritardo in frequenza (FDL): `X_j = FFT_2B(ultimi 2B campioni)`, `Y = IFFT_2B(Σ_k X_{j−k} · H_k)`,
ultimi B campioni validi. Un segmento che inizia al tap D ≥ B produce ogni blocco da ingresso già
disponibile: **latenza 0**. Con D = 2B (segmenti 1–3) il blocco è noto un periodo intero prima dell'uso,
quindi il suo lavoro si può distribuire.

Limite: **10 s a qualsiasi frequenza di campionamento** (tetto assoluto 2^21 tap). Il costo per campione è
∝ N/B: con il segmento 3 un'IR di 10 s ha 57–71 partizioni a ogni frequenza; con i soli segmenti 0–2 della
v0.3 ne aveva 117 a 48 kHz e 467 a 192 kHz.

**Distribuzione del carico.** Tutto il lavoro avviene a passi di 64 campioni. Un blocco dei segmenti 1–3
ha T passi: le due FFT d'ingresso occupano S = max(1, T/16) passi ciascuna, il prodotto-accumulo i T − 4S
successivi (per fette di 1024 bin su tutte le partizioni, così l'accumulatore resta in cache), le due IFFT
gli ultimi 2S. Nessun passo calcola una FFT grande intera.

## 4. Motore in tempo reale (`ConvolutionEngine`)

- Lavora su blocchi di qualsiasi lunghezza, con i passi da 64 legati a un contatore di campioni: l'uscita
  non dipende dalla dimensione del blocco dell'host.
- **True stereo**: una FFT per ingresso condivisa da tutti i percorsi, prodotto-accumulo per percorso,
  una IFFT per uscita. Kernel: mono (1 canale applicato a L e R), stereo (L→L, R→R, nessun termine
  incrociato: un'IR stereo non è true stereo) o true stereo a 4 canali in due ordini (LL LR RL RR oppure
  LL RL LR RR).
- **Cambio di IR senza click e senza perdere la coda**: l'FDL non dipende dal kernel, quindi il nuovo
  kernel gira in un secondo slot finché tutti i segmenti che usa hanno blocchi validi (al massimo due
  periodi del segmento più grande usato: ≈ 0,34 s per le IR oltre 2L, 170 ms sotto), poi un crossfade a guadagno complementare di
  50 ms sostituisce il vecchio. Durante i 50 ms l'uscita è la somma pesata delle due IR.
- **Senza kernel il motore è inattivo** (nessun lavoro); un kernel installato allora riparte da uno stato
  pulito, esatto da quel campione, con fade-in di 50 ms se l'ingresso stava già scorrendo.
- **`reset()` pulisce storie e blocchi**, non le FDL: le voci dell'FDL precedenti al reset sono
  mascherate da un contatore di validità per segmento invece di essere azzerate (un memset di 30 MB sul
  thread audio è escluso). Un cambio in corso si completa con il kernel più recente.
- **Nessuna allocazione** in `process`, `setKernel`, `reset` (test con contatore d'allocazioni).

## 5. Preparazione delle IR (`IrTools`, fuori dal thread audio)

1. **Lettura** (plug-in): WAV / AIFF / FLAC, fino a 12 s; 1 canale = mono, 2 = stereo, 4 = true stereo;
   3 canali usano i primi 2, più di 4 i primi 4. Campioni non finiti sostituiti con 0.
2. **Ricampionamento** alla frequenza della sessione: sinc con finestra di Kaiser (32 attraversamenti
   dello zero, β = 9), fc = min(1, fs_out/fs_in) così che il sottocampionamento filtri al nuovo Nyquist;
   kernel tabulato a 512 punti per campione con interpolazione lineare (errore ≈ 1e−6). Test: seno a
   1 kHz 44,1 → 48 kHz con errore < 1e−3, 30 kHz a 96 kHz attenuato oltre 60 dB scendendo a 48 kHz.
3. **Onset**: primo campione entro 40 dB dal picco, meno 1 ms; poi *IR Start* (ms) e *IR Length* (%).
4. **Fade** a coseno rialzato di 20 ms al taglio, **reverse** opzionale.
5. **Normalizzazione a energia unitaria** sul canale più forte: con 0 dB di livello un ingresso simile a
   rumore mantiene circa la stessa sonorità.

## 6. Analisi delle IR

| Grandezza | Metodo |
|---|---|
| T30, EDT | integrale di Schroeder; regressione −5…−35 dB (T20 se l'IR non scende sotto −36 dB), 0…−10 dB |
| T30 per banda | ottave a 125 Hz, 1 kHz, 8 kHz (Butterworth 4° ordine HP + LP): i centri delle regioni basse / medie / alte, lontano dai crossover 250 Hz / 4 kHz dove due velocità di decadimento si mescolano (stesso metodo di VALIDATION §3) |
| Tempo di mixing | densità d'eco normalizzata (Abel & Huang) ≥ 0,9, finestra di Hann di 20 ms, ricerca nei primi 400 ms; se non raggiunta l'IR è dichiarata "sparsa" |
| Correlazione L/R | coefficiente a ritardo 0 dopo il tempo di mixing (dopo 50 ms se non raggiunto) |

**Rumore di fondo (v0.5).** `findNoiseFloor` segue Lundeby, Vigran, Bietz e Vorländer (1995): incrocio iterativo fra decadimento
e rumore, cinque intervalli per 10 dB, rumore da 7,5 dB oltre l'incrocio. Se l'ultimo decimo dell'IR scende ancora non c'è
rumore di fondo e nulla cambia. Altrimenti la curva di Schroeder si tronca all'incrocio e si aggiunge l'energia che il
decadimento avrebbe portato. Decadimento di 1,2 s con fondo a −50 dB: T30 semplice 1,35 s, compensato 1,215 s.

**Dieci ottave (v0.5).** `IrAnalysis::octaveT60` tiene il decadimento compensato da 31,25 Hz a 16 kHz.

**MATCH REVERB TO IR (v0.5).** `matchDecay` traduce le dieci ottave nei controlli del riverbero algoritmico: *Decay* = T60 a
1 kHz, decay EQ = T60(f)/Decay in ×0,25…×4. *Low/High Decay* tornano a ×1, bande parametriche e pendenze si spengono.

Il T60 letto in un'ottava è quello del suo bordo più lento, e un filtro del 4° ordine lascia entrare anche la vicina (−12 dB al
suo centro): un'ottava breve accanto a una lunga si leggeva fino al doppio del vero. L'accordo usa quindi filtri del 12° ordine
(−36 dB) e poi cerca, con 24 passi di punto fisso, i dieci tempi per i quali un **modello** della risposta (esponenziali con
T60 interpolato fra i centri come fa il decay EQ, energia d'ottava misurata) si legge uguale attraverso gli stessi filtri. Prova
ad anello chiuso: la rete stessa con un decay EQ noto, resa e accordata. Con ottave alternate 2,0 / 1,2 s la lettura semplice dà
1,5–1,7 s per le brevi, l'accordo 1,07–1,17 s; con due profili da sala l'errore massimo è l'11 % da 63 Hz a 8 kHz.

Le ottave senza misura, o con un tempo oltre il triplo della risposta, prendono la vicina. Se le ottave non stanno tutte
nell'intervallo del decay EQ, *Decay* si sposta quanto basta perché l'errore sia minimo; le ottave estreme (31 Hz e 16 kHz, poi 63 Hz e
8 kHz) contano meno.

Non implementato: energy decay relief.

## 7. IR sintetiche incorporate (`SyntheticIr`)

Nessuna registrazione: 12 ricette deterministiche (seme fisso, rigenerazione bit-identica) basate su
**velvet noise** (Järveläinen & Karjalainen 2007; Välimäki et al. 2017): un impulso di segno casuale in
posizione casuale in ogni cella di fs/densità campioni.

- **Bande**: la sequenza è divisa da un banco complementare a fase zero (Butterworth 4° ordine
  avanti-indietro a 250 Hz e 4 kHz: |H_lp|² + |H_hp|² = 1, quindi basse + medie + alte = ingresso
  esattamente); ogni banda ha il suo inviluppo 10^(−3t/T60_banda). Con T60 uguali il risultato è la
  sequenza velvet per un solo esponenziale, senza colorazione.
- **Larghezza**: ogni canale = a·C + b·I_c (C comune, I_c indipendente), a = √ρ, b = √(1−ρ), correlazione
  ρ = 1 − width.
- **Prime riflessioni** opzionali dal modello a sorgenti immagine del motore algoritmico.
- **Famiglie d'inviluppo**: naturale, gated (piatto fino al gate, fade di 15 ms), reverse, nonlinear
  (salita al 40 % e discesa lineare), bloom (attacco 1 − e^{−t/a}).

| IR | Forma | T60 basse / medie / alte | Note |
|---|---|---|---|
| Velvet Room | naturale | 0,9 / 0,8 / 0,5 s | riflessioni (stanza piccola) |
| Velvet Hall | naturale | 3,2 / 2,6 / 1,4 s | riflessioni (sala) |
| Velvet Cathedral | naturale | 7,0 / 6,0 / 3,0 s | 10 s di lunghezza |
| Velvet Plate | naturale | 2,0 / 2,0 / 1,7 s | 6000 impulsi/s, senza riflessioni |
| Dark Velvet Chamber | naturale | 2,0 / 1,6 / 0,6 s | riflessioni |
| Gated Room / Gated Hall | gated | 3,0 / 3,0 / 2,0 s | gate a 320 / 600 ms |
| Reverse Swell / Reverse Long | reverse | 1,4 / 1,2 / 0,8 e 3,0 / 2,6 / 1,6 s | ≈ 2,1 / 4,5 s |
| Nonlinear Burst | nonlinear | 3,0 / 3,0 / 2,0 s | 450 ms |
| Bloom Space | bloom | 4,5 / 4,0 / 2,2 s | attacco 0,4 s |
| Sparse Grain | naturale | 1,8 / 1,5 / 1,0 s | solo 300 impulsi/s: grani udibili |

Le IR velvet restano "sparse" per la misura di Abel & Huang (densità d'eco < 0,9): è una proprietà del
velvet noise, riportata così dall'interfaccia.

### 7.1 Molla (`SpringIr`, sorgente *Spring Tank*, v0.4)

IR calcolata dalla relazione di dispersione di un filo elicoidale. Le onde trasversali di bassa frequenza
di un'elica inestensibile seguono, con x = k·R (numero d'onda per raggio dell'elica),

    ω = ω_t · g(x)/g(x_t),   g(x) = x (1 − x²)/√(1 + x²),   0 ≤ x ≤ x_t = 0,530

x_t è il massimo di g: su questo ramo niente si propaga oltre la frequenza di transizione ω_t. Il ritardo
di gruppo di un attraversamento è τ(ω) = (T/2)/g'(x), T = tempo fra due echi alle basse frequenze: gli
acuti arrivano sempre più tardi fino alla transizione, ed è il "chirp" della molla. L'impulso attraversa
il filo 1, 3, 5… volte prima del pick-up:

    H = q/(1 + r q²),   q = 10^(−3τ/T60) · e^{−i(θ + δ)},   dθ/dω = τ(ω),   r = 0,985

δ è una fase casuale liscia e piccola (l'irregolarità del filo, *Wash*): sbava di più a ogni passaggio e
differisce fra i due pick-up. Da una a tre molle di lunghezza e transizione leggermente diverse, sommate
con segni diversi a sinistra e a destra; passa-alto a 90 Hz dei trasduttori. Controlli: decadimento, tempo
d'eco, transizione, numero di molle, wash (ricostruiscono l'IR). Verificati: tempi d'arrivo per banda,
T60, assenza di energia sopra la transizione, determinismo.

È modellata **una sola serie di chirp per molla** e nulla sopra la transizione: una scelta dopo la
verifica dei brevetti (US 8,391,504 rivendica modelli con due o più modi di propagazione). Non è il modello
di un serbatoio specifico.

### 7.2 Morphing fra IR (`IrMorph`, v0.4)

Un crossfade fra due IR suona come i due spazi insieme (con T60 di 1 e 4 s: due pendenze). Il morphing
divide ogni IR, per bande d'ottava k (coseni rialzati in log f, somma 1), in inviluppo d'energia e_k(t) e
struttura fine s_k = x_k/e_k:

    y_k = e_a^(1−m) e_b^m · (cos(πm/2) s_a + sin(πm/2) s_b)/norma

Livelli e velocità di decadimento si muovono linearmente in dB (1/T60 = (1−m)/T60_a + m/T60_b), con una
sola pendenza; le strutture fini si mescolano a potenza costante. L'inviluppo dell'IR più corta prosegue
con la propria velocità dopo la fine. Agli estremi l'IR è quella di partenza, identica. Le singole
riflessioni non sono appaiate né spostate. È un'**IR progettata**, non lo spazio reale intermedio, e
l'interfaccia lo scrive. Ogni posizione del controllo ricostruisce l'IR fuori dal thread audio (le due
sorgenti restano in cache) e il cambio è il crossfade di §4.

### 7.3 Piastra d'acciaio (`PhysicalIr`, sorgente *Physical Plate*, v0.5)

Lamiera d'acciaio di 0,5 mm, proporzioni 2:1, lunga 1,0–2,4 m, appoggiata ai bordi e tesa. Per ogni modo (m, n)

    k² = (mπ/L_x)² + (nπ/L_y)²,   ω² = (D/ρh) k⁴ + (T/ρh) k²

(flessione di Kirchhoff più il termine di membrana della tensione, velocità 25 m/s). Tutti i modi fino a 18 kHz: circa
17 000 alla dimensione predefinita, 33 589 alla massima. Ogni modo pesa quanto la sua forma nel punto dell'eccitatore e in quello del
pick-up; due pick-up danno sinistra e destra (*Pickups* li allontana). I due non sono l'uno l'immagine dell'altro rispetto al
centro: lì ogni modo avrebbe a destra la stessa ampiezza che a sinistra, a meno del segno, e metà dei modi sparirebbe in mono (ora
uno su dieci perde oltre 15 dB, come per due punti qualsiasi). Smorzamento `T60(f) = Decay / √(1 + (f/Damping)²)`; passa-alto a 40 Hz.

La somma è **esatta nel tempo**: ogni modo è una ricorsione complessa che avanza di 8 campioni alla volta; un modo si lascia quando
è sceso di 100 dB. Nessuna riga spettrale troncata, quindi nessun attacco sbavato e nessun pre-eco. Misura: T20 a 200–600 Hz di
2,07 s contro 1,96 attesi con Decay 2 s e Damping 2 kHz.

È un'**IR calcolata fuori linea** e poi convoluta. Non c'è un banco di filtri modali che elabora l'audio, che è l'oggetto dei
brevetti segnalati in [RESEARCH.md](RESEARCH.md) (non è un parere legale).

### 7.4 Stanza progettata (`PhysicalIr`, sorgente *Room Designer*, v0.5)

Parallelepipedo di dimensioni date, un materiale per pareti, pavimento e soffitto (dieci, con assorbimento per ottava da tabelle
pubblicate e un valore tipico di diffusione). Nove ottave, 63 Hz–16 kHz.

1. **Decadimento**: Eyring per ottava, `T60 = 0,161 V / (−S ln(1 − ᾱ) + 4 m V)`, con l'assorbimento dell'aria m (ISO 9613-1);
   limitato a 0,1–20 s.
2. **Immagini speculari** di ogni ordine (Allen & Berkley): ampiezza `1/(4πr)` per i fattori di riflessione delle superfici colpite
   e l'aria, per ottava. Ogni urto diffonde una quota s dell'energia, quindi lungo il cammino speculare resta `(1 − s)^(ct/ℓ)`,
   ℓ = 4V/S cammino libero medio; si seguono finché ne resta lo 0,01 %, o fino a 250 000 immagini con una dissolvenza al bordo, e
   sempre almeno le sei del primo ordine (in un corridoio lungo e assorbente il suono diretto percorre più strada di quella). Le
   immagini oltre il primo ordine sono spostate di pochi centimetri (De Sena et al. 2015): un reticolo perfetto darebbe echi
   che scivolano in frequenza.
3. **Suono diffuso**: arrivi casuali di segno casuale con l'energia dell'acustica statistica,
   `c/(4πV) · 10^(−6t/T60) · (1 − quota speculare)` al secondo, e la densità dei cammini, `4πc³t²/V` al secondo (dieci volte tanto,
   perché ogni urto ne genera molti). Nulla prima della prima immagine: nessun cammino che tocca una parete è più corto (Fermat). La
   differenza di cammino fra i due pick-up (50 cm) è uniforme in ±50 cm: è esattamente la coerenza di un campo diffuso,
   `sin(kd)/(kd)`.
4. **Ottave**: detta x_b la somma degli arrivi come la sente l'ottava b e L_b il passa-basso al suo bordo superiore, l'uscita è
   `x_ultima + Σ L_b (x_b − x_(b+1))`: con decadimenti uguali è il segnale stesso, senza colorazione.

Rapporto fra riflessioni e coda, costruzione dell'eco e larghezza stereo seguono dalla stanza; nulla è regolato a orecchio. La
risposta comincia quando arriva il suono diretto, che è il dry: il vuoto prima della prima riflessione resta (è l'unica sorgente a cui
non si taglia l'attacco). Il livello è normalizzato come per ogni IR.

| Stanza | T60 a 1 kHz, Eyring → misurato (T20) | Tempo di mixing | L/R |
|---|---|---|---|
| 12 × 20 × 8 m, intonaco e legno | 4,45 → 4,30 s | 83 ms | 0,03 |
| bagno 2,5 × 3,5 × 2,6 m, marmo | 3,88 → 3,75 s | 17 ms | 0,04 |
| sala 24 × 45 × 17 m, pubblico in platea | 1,83 → 1,81 s | 222 ms | 0,05 |
| vano scala 3 × 4 × 15 m, cemento | 5,25 → 5,11 s | 36 ms | 0,09 |

La ripetizione massima dopo 200 ms (autocorrelazione del segnale senza decadimento e sbiancato) è 0,06–0,08, come il rumore
gaussiano: nessun flutter. Costruzione in 0,02–0,4 s su quattro thread, con gli stessi campioni a ogni esecuzione.

Limiti: stanza a scatola, sorgente e microfoni omnidirezionali, nessun modo ondulatorio oltre a quelli delle immagini.

## 8. Modalità ibrida (`ConvolutionNode`, `prepareConvolution`)

Convoluzione della parte iniziale dell'IR + coda algoritmica accordata all'IR. Dalla v0.4:

1. **Decadimento**: T30 dell'IR in dieci bande d'ottava → decay EQ della rete (rapporti limitati a
   0,1–8). Le bande senza un decadimento misurabile prendono quello della vicina. La coda resa è poi
   misurata con lo stesso metodo e i tempi corretti due volte: in un'ottava domina il bordo più lento,
   nell'IR come nella coda, e i due errori si compensano.
2. **Coda**: FDN Hadamard a 16 linee (20–65 ms) con interpolatore passivo, scattering (2,5 ms) e 4 prese
   per linea, diffusori a 4 stadi (3,2 ms), modulazione 0,15 ms a 0,37 Hz. Viene resa offline con la stessa
   struttura del nodo.
3. **Finestra dell'IR**: dal rendering si misura quanto in fretta l'energia della coda raggiunge il suo
   esponenziale, F(t)/F_exp(t), a passi di 1 ms; la curva è resa monotona senza cambiarne l'integrale
   (regressione isotona) e la finestra si chiude esattamente di quanto la coda è entrata:
   `w²(t) = 1 − F(t)/F_exp(t)`. La coda parte allo split meno 30 ms (o metà split).
4. **Livello in dieci bande**: energia che la finestra toglie contro energia della coda per ottava; un EQ
   grafico a 10 bande sulla coda colma la differenza (6 iterazioni sugli spettri).
5. **Tempo reale**: *Hybrid Decay* (scala dei T60) e *Hybrid Tail Level* agiscono senza ricostruire.

**Aggancio senza calo (v0.5, motore *Current*).** Nella v0.4 la finestra si chiudeva quanto la coda raggiungeva il *proprio*
esponenziale. All'inizio però le ottave alte, che muoiono prima, alzano il livello a banda larga di entrambi: la finestra era già
chiusa quando la coda portava metà dell'energia, da cui un calo di 1,9–4,2 dB in 10 ms. Ora la finestra tiene la quota
dell'energia dell'IR che la coda non porta ancora,

    w²(t) = 1 − E_coda(t) / E_IR(t)

su medie di 5 ms, resa monotona senza cambiarne le somme, chiusa al più tardi 60–90 ms dopo l'arrivo dell'ingresso della coda.
Finestra e livelli d'ottava si risolvono insieme (tre giri) e i livelli si accordano dove la coda suona da sola. Il diffusore
d'ingresso della coda è lungo 16 ms (era 3,2) e ogni linea riceve energia in proporzione alla sua lunghezza, così i primi
passaggi escono già al livello di regime. Attorno allo split il livello resta entro **−1,0…+1,3 dB** dalla convoluzione completa
(era −4,2…+2,4).

Risultati (VALIDATION §6): **EDT entro il 7 %** della convoluzione completa in 9 casi su 10 (−10 % nel
decimo; nella v0.3 era più corto del 2–21 %), T30 d'ottava entro il 6 %, C80 entro 0,5 dB (era fino a
+2 dB), livello dopo lo split entro ±1 dB. Il calo di 1–3 dB nei 10 ms in cui la coda comincia, rimasto nella v0.4, è tolto nella v0.5. Le IR non esponenziali (gated,
reverse, bloom) si accordano peggio: la modalità ibrida è pensata per decadimenti naturali.

Un'IR che finisce prima che la finestra si chiuda la lascia aperta: non c'è nulla che la coda debba continuare (nella v0.4
un'IR di pochi campioni riceveva una coda).

**Coda ad anello (v0.6, motori *Current* e *Classic 0.6*).** La coda ibrida è la rete della v0.6 ([RING_THEORY.md](RING_THEORY.md)): 16 linee da 5 a 150 ms,
diffusore a otto stadi di 1,6 ms che decade con lei. Parte densa e a piena energia dal primo campione, quindi la finestra dell'IR si chiude prima e
non serve più il lungo diffusore d'ingresso della v0.5. Finestra, livelli d'ottava e doppia correzione dei tempi sono gli stessi.

Con il motore *Classic 0.5* restano la coda e l'aggancio della v0.5. Con il motore *Classic 0.3* restano la coda, l'accordo in tre bande e la finestra di 30 ms della v0.3; con *Classic 0.4* l'aggancio della v0.4, identico al bit.

## 9. Nodo CONV nel grafo ZUEIM

Catena: pre-delay (≤ 500 ms) → convoluzione (+ coda ibrida) → low cut / high cut (Butterworth 2° ordine,
filtri d'uscita, non EQ di decadimento) → larghezza M/S (0…200 %) → livello. Nodo 7 di 8 nel grafo,
72 mandate (vedi [ROUTING.md](ROUTING.md)).

**Bound di guadagno per l'analisi di stabilità**: γ = livello · max(1, width) · (‖H‖∞ + coda), con
‖H‖∞ stimato in preparazione — kernel stereo/mono: max_ω max(|H_LL|, |H_RR|); true stereo: max_ω ‖H(ω)‖_F
(≥ valore singolare massimo) — su una griglia FFT ≥ 4× la lunghezza dell'IR più 1 dB di margine contro
i picchi tra i punti; IR oltre 2^19 tap divise in segmenti e maggiorate per frequenza con la
disuguaglianza triangolare |H| ≤ Σ_s |H_s|. Termine della coda: guadagno · shelf massimo / (1 −
maxLoopGain), come per il nodo Late Tail. **Nota**: ‖H‖∞ è una stima numerica con margine (verificata nei
test contro una DTFT densa), non un limite dimostrato come quelli analitici degli altri nodi. Un'IR di
riverbero normalizzata a energia unitaria ha picchi spettrali di ≈ 10 dB: un anello di retroazione
attraverso CONV richiede mandate basse.

## 10. Plug-in: costruzione, consegna e memoria (`ConvolutionManager`)

- Un thread di lavoro osserva i parametri che cambiano il kernel (sorgente, start, lunghezza, reverse,
  modo, split, ordine a 4 canali), il file dell'utente e la frequenza di campionamento; quando restano
  fermi 120 ms costruisce i dati del nodo. Costruisce solo se il nodo è (o è stato) acceso. Gira a
  priorità normale: a priorità bassa (`THREAD_PRIORITY_LOWEST` su Windows), con tutti i core occupati da
  altri processi, il sistema lo lasciava quasi fermo per oltre 30 s (osservato nel test di regressione
  dei preset); il thread audio ha comunque priorità real-time.
- **Consegna senza lock**: puntatore atomico unico (`exchange`); il thread audio lo prende, lo installa
  e ne conferma il numero di serie. Un oggetto viene liberato dal thread di lavoro solo quando un
  oggetto più recente è stato confermato **e** il motore dichiara il vecchio non più in uso (il suo
  kernel può essere ancora in dissolvenza). Un oggetto mai installato è liberato subito. Mentre due IR
  sono in dissolvenza la successiva aspetta, altrimenti la dissolvenza si interromperebbe con un salto.
- `prepareToPlay` svuota il motore: l'oggetto più recente, se è della stessa frequenza, viene
  **reinstallato** (`installLatest`, sotto lock: il thread audio è fermo). Gli host lo chiamano a ogni
  attivazione; fino alla v0.3 dopo una seconda chiamata la convoluzione restava muta finché un controllo
  dell'IR non si muoveva. Per un'altra frequenza il thread ricostruisce; in rendering offline
  `prepareToPlay` aspetta il risultato (al massimo 30 s).
- Chiudere il plug-in annulla una costruzione in corso: ogni passo lungo (piastra, stanza, accordo ibrido, cattura) guarda se deve
  smettere, e il distruttore aspetta che il thread finisca da sé. Un thread interrotto a forza porterebbe con sé l'host.
- Se la memoria non basta (`std::bad_alloc`, anche in un thread d'appoggio di `parallelFor`) resta la risposta di prima e il
  pannello lo dice.
- Stato: il percorso del file IR dell'utente è salvato con la sessione (`convIrFile`); i preset utente
  in cui il file è sorgente A, o sorgente B con morphing, salvano `irFile`. I preset di fabbrica usano solo le IR incorporate.
- **Cattura**: il riverbero algoritmico corrente (tutti i nodi tranne CONV, solo wet, senza protezione
  d'uscita, e dalla v0.4 senza controlli intelligenti, ducking e freeze, che reagiscono al livello di un
  segnale e non a un impulso; lunghezza dal decadimento reale, decay EQ e pendenze compresi) è reso come IR true stereo LL, LR, RL, RR (≤ 10 s, tagliata a −100 dB) in
  `Documenti/ZYGOTE REVERB/IR Captures/` e caricato come IR utente. Con modulazione attiva la cattura è
  un'istantanea di un sistema tempo-variante.

## 11. Morphing

Vedi §7.2. Un crossfade continuo tra due convolutori equivale a convolvere con la somma pesata delle IR
(riflessioni raddoppiate, due pendenze); interpolazioni DTW valgono solo per prime riflessioni e piccoli
spostamenti: per questo il morphing lavora sugli inviluppi.

## 12. Misure

Precisione: uscita del nodo contro IR elaborata, errore massimo 8,8e−9 (−135 dB rispetto al picco),
primo campione d'uscita al campione 0 (latenza zero); nei test unitari errore < 2e−5 contro la
convoluzione diretta con ingressi casuali e < 2e−6 per IR di 150 000 tap a 48, 96 e 192 kHz con blocchi di
lunghezza casuale. CPU e aggancio ibrido in [VALIDATION.md](VALIDATION.md) §1 e §6.

## 13. Licenze delle IR

Nessuna IR di terzi è inclusa: le 12 IR incorporate, la molla, la piastra e la stanza sono generate dal codice. Includibili in futuro solo
IR proprie o con licenza verificata record per record (es. OpenAIR CC BY 4.0 con attribuzione); solo
riferimento per EchoThief, MIT IR Survey, Voxengo; mai IR catturate da unità hardware commerciali. Le IR
caricate dall'utente restano sul suo disco e non sono copiate nei preset (solo il percorso).
