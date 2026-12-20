# ZYGOTE REVERB — Motore di convoluzione (progetto, milestone M5)

Stato: **progettato, non ancora implementato** (previsto per la v0.2). Già presente: la FFT reale e
complessa della libreria (`Source/DSP/Core/Fft.*`), testata contro una DFT ingenua. Le scelte sotto
derivano dalla ricerca ([RESEARCH.md](RESEARCH.md), note "convolution_ir_hybrid").

## 1. Perché un motore proprio

`juce::dsp::Convolution` gestisce al massimo due canali senza termini incrociati (niente true stereo),
usa una sola coda uniforme e soglie fisse di trim/normalizzazione. Il motore di ZYGOTE REVERB
riprenderà il suo schema di caricamento (thread in background, coda lock-free, scambio con crossfade di
50 ms, rilascio della memoria fuori dal thread audio) ma con partizioni configurabili e true stereo.

## 2. FFT reale

`RealFft` calcola la DFT di N campioni reali con una FFT complessa di N/2 punti più un passo di
separazione: `z[k] = x[2k] + i x[2k+1]`, `Z = FFT(z)`,
`E[k] = (Z[k] + Z*[N/2−k])/2`, `O[k] = (Z[k] − Z*[N/2−k])/(2i)`, `X[k] = E[k] + W^k O[k]`,
`W = e^{−2πi/N}`, k = 0 … N/2. L'inversa include il fattore 1/N.

## 3. Convoluzione partizionata

- **UPOLS** (uniformly partitioned overlap-save) con linea di ritardo in frequenza: costo dominante del
  prodotto-accumulo ≈ 8·N/B flop per campione (stima derivata, da verificare con i modelli di Wefers e
  con benchmark): 2 s di IR a B = 64 ≈ 12 000 flop/campione, a B = 4096 ≈ 190.
- **Partizionamento non uniforme**: blocchi che crescono ×4 per segmento, ogni segmento che inizia a
  2·B_s; ≈ 340 flop/campione a 64 campioni di latenza (stima). Il lavoro delle FFT grandi verrà
  distribuito sui callback (nessun thread obbligatorio, costo per blocco costante).
- **Latenza**: selezionabile (0 con testa in forma diretta, oppure B campioni) e sempre riportata
  all'host.
- **True stereo** (4 percorsi LL, LR, RL, RR): una FFT per ingresso, somma nel dominio della frequenza,
  2 FFT + 2 IFFT + 4 prodotti-accumulo per blocco. Ordine dei canali del file selezionabile (le
  convenzioni differiscono tra strumenti).

## 4. Analisi delle IR

Pipeline: onset (−20 dB dal picco), trim, normalizzazione, curva EDC per ottava (Schroeder con
troncamento di Lundeby), T30/EDT per banda, energy decay relief, densità d'eco, correlazione L/R.
Questi parametri pilotano la modalità ibrida e i controlli "comprensibili" (decadimento, colore).

## 5. Modalità ibrida

Prime riflessioni per convoluzione + coda FDN: filtri d'assorbimento dell'FDN da RT(f) dell'IR (via
EDR), filtro di correzione `√(EDR_h / EDR_FDN)` al tempo di mixing, regola `Σ τ_k ≥ RT0`
(Carpentier, Noisternig & Warusfel, DAFx 2014); crossfade a potenza complementare tra le due parti
(una finestra di Hann non funziona in tempo reale secondo la letteratura).

## 6. Morphing: limiti dichiarati

Un crossfade tra due convolutori equivale a convolvere con la somma pesata delle IR: riflessioni
raddoppiate, filtraggio a pettine per IR simili ma traslate. L'interpolazione DTW vale solo per prime
riflessioni e piccoli spostamenti; la fase non si interpola in modo significativo. Modalità previste:
crossfade (con avviso), morph parametrico tramite l'FDN, morph spettrale offline.

## 7. Licenze delle IR

Nessuna IR di terzi è inclusa. Includibili solo IR proprie o con licenza verificata record per record
(es. OpenAIR CC BY 4.0 con attribuzione); solo riferimento per EchoThief, MIT IR Survey, Voxengo; mai
IR catturate da unità hardware commerciali.
