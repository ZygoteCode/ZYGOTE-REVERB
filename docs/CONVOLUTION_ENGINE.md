# ZYGOTE REVERB — Motore di convoluzione e modalità ibrida (v0.2)

Stato: **implementato** nella v0.2. Codice: `Source/DSP/Convolution/` (`ConvolutionKernel`,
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
include il fattore 1/N. Dimensioni fino a 2^21 punti reali.

## 3. Piano delle partizioni (`ConvolutionPlan`)

| Parte | Blocco B | Tap coperti | Lavoro |
|---|---|---|---|
| testa | — | [0, 64) | FIR in forma diretta, per campione |
| segmento 0 | 64 | [64, 1024) | 15 partizioni, calcolate al confine del blocco |
| segmento 1 | 512 | [1024, 8192) | 14 partizioni, prodotto-accumulo distribuito sul periodo |
| segmento 2 | 4096 | [8192, N) | fino a (N − 8192)/4096 partizioni, distribuito sul periodo |

Ogni segmento è un overlap-save uniforme con linea di ritardo in frequenza (FDL):
`X_j = FFT_2B(ultimi 2B campioni)`, `Y = IFFT_2B(Σ_k X_{j−k} · H_k)`, ultimi B campioni validi. Un
segmento che inizia al tap D ≥ B produce ogni blocco da ingresso già disponibile: **latenza 0**. Con
D = 2B (segmenti 1 e 2) il blocco è noto un periodo intero prima dell'uso, quindi i suoi prodotti-
accumulo (P · percorsi elementi) sono distribuiti uniformemente sul periodo (elemento m al campione
⌊m·B/M⌋): un'IR lunga non concentra il lavoro in un callback.

Limite: **10 s a qualsiasi frequenza di campionamento** (capacità delle FDL fissata in `prepare(fs)`:
115 partizioni del segmento 2 a 48 kHz, 467 a 192 kHz; tetto assoluto 2^21 tap). Un kernel più lungo
della capacità è tagliato senza leggere oltre la FDL.

Distribuzione del carico nei segmenti 1 e 2: le due FFT d'ingresso, gli elementi di prodotto-accumulo e
le due IFFT d'uscita di un periodo hanno istanti propri (B/32, 2B/32, [3B/32, 29B/32), 30B/32, 31B/32):
nessun campione calcola più di una FFT grande (prima della correzione, fino a 4 FFT da 8192 punti
cadevano nello stesso campione: picco di 450…630 µs su blocchi da 64 campioni, ora ~100 µs; VALIDATION
§6). La FFT d'ingresso ritardata usa comunque la finestra che termina al confine (storia di 16 384
campioni). Differenza dichiarata rispetto al progetto iniziale: la latenza non è selezionabile (sempre 0).

## 4. Motore in tempo reale (`ConvolutionEngine`)

- **Per campione**, con confini di blocco su un contatore di campioni: l'uscita non dipende dalla
  dimensione del blocco dell'host.
- **True stereo**: una FFT per ingresso condivisa da tutti i percorsi, prodotto-accumulo per percorso,
  una IFFT per uscita. Kernel: mono (1 canale applicato a L e R), stereo (L→L, R→R, nessun termine
  incrociato: un'IR stereo non è true stereo) o true stereo a 4 canali in due ordini (LL LR RL RR oppure
  LL RL LR RR).
- **Cambio di IR senza click e senza perdere la coda**: l'FDL non dipende dal kernel, quindi il nuovo
  kernel gira in un secondo slot finché tutti i suoi segmenti hanno blocchi validi (al massimo due
  periodi del segmento più grande, ≈ 170 ms a 48 kHz), poi un crossfade a guadagno complementare di
  50 ms sostituisce il vecchio. Durante i 50 ms l'uscita è la somma pesata delle due IR.
- **Senza kernel il motore è inattivo** (nessun lavoro); un kernel installato allora riparte da uno stato
  pulito, esatto da quel campione, con fade-in di 50 ms se l'ingresso stava già scorrendo.
- **`reset()` in O(64k campioni)**, non O(dimensione FDL): le voci dell'FDL precedenti al reset sono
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

Non implementati rispetto al progetto: troncamento di Lundeby del rumore di fondo (un'IR con rumore di
fondo alto può allungare il T30 stimato) ed energy decay relief.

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

## 8. Modalità ibrida (`ConvolutionNode`, `prepareConvolution`)

Convoluzione delle prime riflessioni + coda algoritmica accordata all'IR.

1. **Finestra**: l'IR fino allo *split* t_s (40…500 ms), con discesa a coseno rialzato negli ultimi
   F = min(30 ms, t_s/2): w(t). Il kernel contiene solo questa parte (convoluzione corta ed economica).
2. **Coda**: FDN Hadamard a 16 linee (20…65 ms, lunghezze prime), diffusori d'ingresso a 4 stadi
   (8 ms, g = 0,6), modulazione 0,15 ms a 0,37 Hz. Ingresso ritardato di t_s − F − 20 ms, così la prima
   uscita cade all'inizio della discesa della finestra.
3. **Decadimento**: T60 basse / medie / alte = T30 d'ottava dell'IR (125 Hz / 1 kHz / 8 kHz; fallback al
   T30 a banda larga), limitati a 0,1…30 s, con gli shelf di decadimento dell'FDN a 250 Hz / 4 kHz.
4. **Livello in tre bande**: energia bersaglio per ottava `E_b = Σ_t (1 − w(t)²) · (y_L,b² + y_R,b²)`
   (l'energia che la finestra toglie, con eccitazione mono L+R); la coda è resa offline con la stessa
   struttura, poi guadagno a banda larga + shelf a 250 Hz / 4 kHz sono raffinati iterativamente (5
   passi) sulla resa filtrata. Residuo riportato per banda (nei test < 0,5 dB).
5. **Tempo reale**: *Hybrid Decay* (scala dei T60) e *Hybrid Tail Level* agiscono senza ricostruire.

Risultati (VALIDATION §6): T30 entro lo 0…6 %, energia tardiva per banda entro ±0,9 dB. **Limite
misurato**: EDT più corto dell'8…20 % — l'FDN impiega un giro delle sue linee (20…65 ms) per arrivare a
piena densità, quindi l'energia intorno allo split cala leggermente. Le IR non esponenziali (gated,
reverse, bloom) si accordano peggio: la modalità ibrida è pensata per decadimenti naturali.

Differenza dal progetto: invece del filtro di correzione √(EDR_h / EDR_FDN) al tempo di mixing
(Carpentier, Noisternig & Warusfel 2014) si usano T30 d'ottava + accordo di livello in tre bande misurato
su una resa della coda.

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
  kernel può essere ancora in dissolvenza). Un oggetto mai preso dal thread audio è liberato subito.
- `prepareToPlay` scarta i dati costruiti per un'altra frequenza; il thread li ricostruisce.
- Stato: il percorso del file IR dell'utente è salvato con la sessione (`convIrFile`); i preset utente
  con sorgente "User IR File" salvano `irFile`. I preset di fabbrica usano solo le IR incorporate.
- **Cattura**: il riverbero algoritmico corrente (tutti i nodi tranne CONV, solo wet, senza protezione
  d'uscita) è reso come IR true stereo LL, LR, RL, RR (≤ 10 s, tagliata a −100 dB) in
  `Documenti/ZYGOTE REVERB/IR Captures/` e caricato come IR utente. Con modulazione attiva la cattura è
  un'istantanea di un sistema tempo-variante.

## 11. Morphing: non implementato

Il cambio di IR è il crossfade di §4. Un crossfade continuo tra due convolutori equivale a convolvere
con la somma pesata delle IR (riflessioni raddoppiate, filtraggio a pettine per IR simili ma traslate);
interpolazioni DTW valgono solo per prime riflessioni e piccoli spostamenti. Rimandato.

## 12. Misure (build v0.2.0, Windows x64, un core)

Precisione: uscita del nodo contro IR elaborata, errore massimo 8,8e−9 (−135 dB rispetto al picco),
primo campione d'uscita al campione 0 (latenza zero); nei test unitari, contro convoluzione diretta con
ingressi casuali, errore < 2e−5 per IR da 50 a 20 000 tap. CPU (48 kHz, macchina condivisa, ordine di
grandezza): 2,2 % di un core per un'IR stereo di 0,5 s, 3,5 % per 10 s, 5,5 % per 10 s true stereo, 3,8 %
in modalità ibrida; blocco da 64 campioni più pesante del ciclo 104 µs (8 % del blocco). Dettagli e
avvertenze in [VALIDATION.md](VALIDATION.md) §1 e §6.

## 13. Licenze delle IR

Nessuna IR di terzi è inclusa: le 12 IR incorporate sono generate dal codice. Includibili in futuro solo
IR proprie o con licenza verificata record per record (es. OpenAIR CC BY 4.0 con attribuzione); solo
riferimento per EchoThief, MIT IR Survey, Voxengo; mai IR catturate da unità hardware commerciali. Le IR
caricate dall'utente restano sul suo disco e non sono copiate nei preset (solo il percorso).
