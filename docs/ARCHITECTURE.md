# ZYGOTE REVERB — Architettura

Questo documento descrive l'architettura del plug-in così come è implementata. Le equazioni sono in
[MATHEMATICAL_MODEL.md](MATHEMATICAL_MODEL.md); i dettagli per componente in
[FDN_THEORY.md](FDN_THEORY.md), [ROUTING.md](ROUTING.md), [MODULATION.md](MODULATION.md),
[ALGORITHMS.md](ALGORITHMS.md), [CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md), [EQ.md](EQ.md),
[SMART.md](SMART.md), [PARAMETERS.md](PARAMETERS.md);
la base bibliografica in
[RESEARCH.md](RESEARCH.md).

## 1. Struttura del codice

| Livello | Cartella | Dipendenze | Contenuto |
|---|---|---|---|
| Libreria DSP | `Source/DSP` | nessuna (C++20 puro) | tutto il trattamento del segnale, i modelli d'algoritmo, la tabella dei parametri e la loro mappatura sul motore |
| Plug-in | `Source/Plugin`, `Source/GUI`, `Source/Presets` | JUCE 9 | adattamento host (parametri, tempo, stato, bypass), editor, preset |
| Strumenti | `Tools` | libreria DSP / plug-in | snapshot dell'interfaccia (con parametri, pagina EQ e analisi della coda), rendering offline (anche con il nodo CONV), CPU (anche del sistema EQ e dei controlli intelligenti), tabella dei parametri |
| Test | `Tests` | Catch2 | test unitari, di stabilità, di invarianza e real-time della libreria DSP |
| Misure | `Research/Python` | NumPy, SciPy | metriche ISO 3382, densità d'eco, correlazione (harness di misura) |

La libreria DSP non conosce JUCE: il plug-in, gli strumenti e i test compilano lo stesso codice, e la
mappatura parametri → motore è una funzione pura testabile senza host.

## 2. ZUSTE — ZYGOTE Unified Spatial & Temporal Engine

`ZusteEngine` (`Source/DSP/Engine/ZusteEngine.*`) è il motore. Le sei componenti richieste dalla
specifica corrispondono a queste parti del codice:

| Componente della specifica | Implementazione |
|---|---|
| Acoustic Field Engine | `FeedbackDelayNetwork` (FDN 4–32 linee, matrici ortogonali, decadimento a tre bande, modulazione) preceduto da `AllpassDiffuser`; i sei modelli d'algoritmo (`AlgorithmModels`) ne fissano la struttura |
| Temporal Reflection Engine | pre-delay, `ImageSourceModel` (sorgenti immagine, due ricevitori) e `EarlyReflections` (multi-tap con assorbimento per ordine), offset early → coda calcolato dal tempo di mixing percettivo |
| Spatial Modulation Engine | `ChorusEngine`, `FlangerEngine`, modulazione delle linee dell'FDN, decorrelazione L/R delle uscite dell'FDN, larghezza Mid/Side |
| Spectral Evolution Engine | decadimento per banda (T60 basse/medie/alte con crossover) e **decay EQ** (v0.3: 10 moltiplicatori d'ottava e 2 bande parametriche) realizzati dai filtri di attenuazione delle linee; **feedback EQ** e filtri nel loop di delay e ping-pong; smorzamento per ordine delle riflessioni; **EQ parametrici** per posizione (ingresso, early, late, delay, uscita) ed **EQ grafici** 10/15/31 bande (ingresso, uscita); modulation EQ di chorus e flanger; vedi [EQ.md](EQ.md) |
| Controlli intelligenti (v0.3, specifica §13) | `SmartProcessor`: ducking a banda piena (ingresso o bus sidechain), guardia dei transienti, de-esser del feed, tamer dei medio-bassi e damping adattivo sul bus wet; `analyseTail` + `TailAnalyzer`: analisi delle risonanze della coda fuori dal thread audio; vedi [SMART.md](SMART.md) |
| Convoluzione e ibrido (v0.2, motori della specifica §5.4) | `ConvolutionNode`: convoluzione partizionata non uniforme a latenza zero (true stereo), IR sintetiche incorporate, analisi delle IR, modalità ibrida IR + coda FDN accordata; vedi [CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md) |
| Effect Interaction Matrix | `InteractionMatrix` (ZUEIM): grafo tra i nodi con analisi di stabilità, vedi [ROUTING.md](ROUTING.md) |
| Output Reconstruction Engine | dry/wet, larghezza M/S, EQ wet, guadagni, Cycle Guard e protezione d'uscita, meter |

### 2.1 Flusso del segnale

```
input ──► gain ──┬──────────────────────────────────────────────────────────────── dry ──┐
                 │                                                                       │
                 ▼                                                                       ▼
   EQ ingresso (grafico, parametrico) ─► de-esser ─► guardia transienti (feed ER/LT/CV)   (+) ──► protezione ──► output
                 │                                                                       ▲
                 ▼                                                                       │
        ┌─────────── grafo ZUEIM (blocchi di 64, vedi 2.3) ──────────┐                   │
        │ EARLY·TAIL·DELAY·PING-PONG·CHORUS·FLANGER·DIFF·CONV (8 nodi) │                   │
        │  EQ sulle uscite di EARLY, TAIL, DELAY, PING-PONG            │                   │
        │  decay EQ dentro TAIL, feedback EQ dentro DELAY e PING-PONG  │                   │
        │  ducking dei nodi (destinazioni "Reverb" e "Late")           │                   │
        └── bus wet ──► low/high cut ──► tamer / damping ──► EQ uscita (grafico, par.) ──► ducking wet ──► M/S ┘
                                         chiave del ducking: ingresso o bus sidechain
```

Ogni nodo è valutato una volta per campione, nell'ordine dell'enumerazione `Node`. Un arco verso un
nodo già valutato in quel campione ("arco di ritorno") porta un campione di ritardo: così qualunque
grafo, cicli compresi, è causale e produce esattamente lo stesso segnale per qualunque dimensione di
blocco dell'host (verificato dai test).

### 2.2 Contratto real-time

- Nessuna allocazione, lock, I/O o logging nel callback audio: tutte le linee di ritardo sono allocate
  in `prepare()`. I test contano le allocazioni durante `process()` e `setSettings()` (devono essere 0).
- Stato ricorsivo in doppia precisione; flush-to-zero/denormals-are-zero attivi durante il processing.
- Ogni parametro sensibile è levigato: mandate e on/off dei nodi (20 ms), guadagni (20 ms), pre-delay
  (glide 50 ms), cambi di tempo di delay (crossfade 40 ms o glide), geometria delle riflessioni
  (crossfade 30 ms), freeze (50 ms).
- Latenza: 0 campioni, riportata all'host (`setLatencySamples`), anche con il nodo CONV.
- Dati del nodo CONV (kernel, accordo della coda ibrida) costruiti da un thread di lavoro del plug-in e
  consegnati con un puntatore atomico; la memoria è liberata solo da quel thread, dopo la conferma di un
  oggetto più recente e quando il motore non la usa più (CONVOLUTION_ENGINE §10). `reset()` del nodo non
  azzera le FDL (maschera di validità), quindi non costa più di qualche decina di microsecondi.

### 2.3 Blocchi e kernel vettoriali (v0.4)

Il motore lavora a blocchi di 64 campioni in quattro fasi: ingresso (guadagno, EQ, controlli sul feed),
grafo, bus wet (tagli, EQ, ducking), miscela e protezione. Se il grafo non ha archi di ritorno e nessun
livello si sta muovendo, ogni nodo elabora il blocco intero; altrimenti il blocco è valutato campione per
campione come descritto sopra. I due percorsi danno **gli stessi campioni** (test con blocchi casuali).

I cicli pesanti (letture e filtri dell'FDN, Hadamard, cascata SVF, FFT, prodotto-accumulo complesso, FIR)
sono modelli C++ sul tipo vettore, compilati due volte: SSE2 e, in unità separate, AVX2. La CPU è
interrogata una volta (`CpuFeatures`). Regole (`Core/Simd.h`): solo somme, sottrazioni e prodotti, **mai
FMA**, così ogni operazione è arrotondata correttamente e le due versioni producono bit per bit lo stesso
risultato; nessuna funzione inline condivisa con unità non AVX2.

La mappatura parametri → motore si ripete solo quando un parametro o il tempo cambia.

### 2.4 Motore sonoro e compatibilità

Il parametro *Sound Engine* sceglie fra **Current** e **Classic 0.3**. Classic conserva struttura della
rete, riflessioni, attacco della coda, bande bilineari e modalità ibrida della v0.3. Le sessioni con
`stateVersion` 1 e i preset con `schemaVersion` 1 si caricano con Classic: suonano come quando sono stati
salvati (unica differenza: i segni fissi delle uscite della rete, FDN_THEORY §2).

### 2.5 Spegnere senza carichi improvvisi (v0.4)

Le memorie dei nodi sono grandi (23 MB a 48 kHz, 92 MB a 192 kHz con tutto acceso): azzerarle in un colpo dura
2–10 ms, più di un blocco breve. Un nodo spento, o tutto il motore in bypass, tace subito e viene azzerato a
fette di 2 kB per campione (`SlicedClear.h`); può suonare di nuovo appena è pulito, al più tardi un quarto di
secondo dopo a 48 kHz. Fino alla v0.3 l'azzeramento era intero e poteva far saltare l'audio con blocchi brevi.

## 3. ZAEA — ZYGOTE Acoustic Evolution Architecture

ZAEA è la parte che governa come il suono evolve nel tempo e nella frequenza. Stato attuale (v0.1):

- **Decadimento dipendente dalla frequenza** — T60 per tre bande, implementato nei filtri di
  attenuazione di ogni linea dell'FDN (non come EQ d'uscita): ogni linea perde 60·m/(fs·T60(f)) dB per
  passaggio. Il display "DECAY" mostra la curva T60(f) calcolata dalla risposta effettiva di quei filtri.
- **Evoluzione spettrale della coda** — conseguenza diretta di T60 diversi per banda: con T60 alti più
  brevi la coda si scurisce mentre decade (la specifica lo chiede espressamente "non con un EQ finale").
- **Fasi del decadimento** — riflessioni iniziali (sorgenti immagine) → crescita di densità (diffusione
  allpass in ingresso, modelli con linee corte) → coda (FDN). La finestra delle riflessioni e l'attacco
  della coda derivano dal tempo di mixing percettivo di Lindau et al. (JAES 2012).
- **Densità** — vincolata dalla regola di Schroeder sulla densità modale (Σm ≥ 0,15·T60·fs): il numero
  di linee sale automaticamente quando il decadimento lo richiede.

- **Decay EQ (v0.3)** — sopra il decadimento a tre bande, 10 moltiplicatori di T60 d'ottava e 2 bande
  parametriche: per ogni linea un secondo stadio di 10 bell d'ottava (guadagni ai minimi quadrati sulla
  matrice d'interazione) più 2 bell, con guardia di contrattività; il display EQ ne mostra il
  moltiplicatore effettivo ([EQ.md](EQ.md) §5).

- **Pendenze (v0.4)** — fino a tre velocità di decadimento contemporanee (gruppi di linee), con la curva
  disegnabile nel pannello SHAPE ([FDN_THEORY.md](FDN_THEORY.md) §9).

Pianificato (roadmap): correzione tonale di Jot opzionale, bande decay in dB/s.

## 4. Interfaccia

L'editor (`Source/Plugin/PluginEditor.*`) usa lo stesso linguaggio visivo di ZYGOTE COMP (tema,
look-and-feel, manopole, meter, barra preset): grafite scura, metallo sobrio, un colore d'accento per
ogni nodo. Quattro display di analisi (DECAY, EARLY, GRAPH, EQ) mostrano viste del modello derivate dalla
stessa mappatura parametri → motore usata dal thread audio — non misure di una stanza fisica. Il display
EQ (v0.3) separa le risposte in frequenza degli EQ (dB) dal decay EQ (moltiplicatore di T60) e permette
di modificare le bande trascinandole; il pannello EQ ha una pagina per posizione e la pagina TAIL
dell'analisi delle risonanze; il pannello SMART mostra i controlli intelligenti con la loro attività. I pannelli dei
moduli sono generati dalla tabella dei parametri; il pannello ROUTING contiene la matrice delle 72
mandate, gli interruttori degli 8 nodi, i preset di routing e il Cycle Guard. Il pannello SHAPE (v0.4)
contiene le pendenze del decadimento con la curva disegnabile e lo shimmer. Il pannello CONVOLUTION
(v0.2) ha sorgente IR, morphing verso una seconda IR e controlli della molla (v0.4), caricamento file, cattura del riverbero corrente, modo, e un display dell'IR con
inviluppo, split ibrido, coda accordata e analisi (T30, EDT, T30 d'ottava, tempo di mixing, correlazione,
bound di guadagno).

## 5. Stato e preset

Lo stato dell'host è l'albero dei parametri JUCE con l'attributo `stateVersion` (2 dalla v0.4); i
parametri assenti in stati vecchi prendono il valore di default, tranne `engine` (Classic 0.3 per gli
stati di versione 1). I preset sono file JSON versionati (`zygote-reverb-preset`,
vedi [PRESETS.md](PRESETS.md)); bypass, Cycle Guard e protezione d'uscita sono impostazioni di sessione
che i preset non salvano né applicano. Il percorso del file IR dell'utente è un attributo dello stato
(`convIrFile`) e, nei preset utente con sorgente "User IR File", il campo `irFile`.

## 6. Licenze

- ZYGOTE REVERB: **GNU AGPL-3.0-only** (file `LICENSE`).
- JUCE 9.0.7: usato con l'opzione AGPLv3 (doppia licenza AGPLv3 / EULA commerciale JUCE 9).
- VST3 SDK 3.8 (incluso in JUCE): licenza MIT.
- Catch2 3.16.1: BSL-1.0 (solo test). NumPy/SciPy/Matplotlib: licenze permissive (solo strumenti di
  misura, non distribuiti nel plug-in).
- FFT: implementazione propria (nessuna dipendenza esterna); FFTW (GPL) deliberatamente evitata.
- Nessuna risposta all'impulso di terzi è inclusa: le IR del nodo CONV sono generate dal codice (velvet
  noise, molla). Per eventuali IR future valgono le regole di [RESEARCH.md](RESEARCH.md): solo IR
  proprie o con licenza verificata record per record (es. CC BY 4.0), mai IR catturate da unità
  hardware commerciali.
- Ogni release binaria è accompagnata dal sorgente completo corrispondente (tag Git) e da
  `THIRD_PARTY_NOTICES.md`.
