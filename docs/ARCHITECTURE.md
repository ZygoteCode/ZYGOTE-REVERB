# ZYGOTE REVERB — Architettura

Questo documento descrive l'architettura del plug-in così come è implementata. Le equazioni sono in
[MATHEMATICAL_MODEL.md](MATHEMATICAL_MODEL.md); i dettagli per componente in
[FDN_THEORY.md](FDN_THEORY.md), [ROUTING.md](ROUTING.md), [MODULATION.md](MODULATION.md),
[ALGORITHMS.md](ALGORITHMS.md), [CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md), [PARAMETERS.md](PARAMETERS.md);
la base bibliografica in
[RESEARCH.md](RESEARCH.md).

## 1. Struttura del codice

| Livello | Cartella | Dipendenze | Contenuto |
|---|---|---|---|
| Libreria DSP | `Source/DSP` | nessuna (C++20 puro) | tutto il trattamento del segnale, i modelli d'algoritmo, la tabella dei parametri e la loro mappatura sul motore |
| Plug-in | `Source/Plugin`, `Source/GUI`, `Source/Presets` | JUCE 9 | adattamento host (parametri, tempo, stato, bypass), editor, preset |
| Strumenti | `Tools` | libreria DSP / plug-in | snapshot dell'interfaccia, rendering offline (anche con il nodo CONV), CPU, tabella dei parametri |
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
| Spectral Evolution Engine | decadimento per banda (T60 basse/medie/alte con crossover) realizzato dai filtri di attenuazione delle linee; filtri nel feedback di delay e ping-pong; smorzamento per ordine delle riflessioni; EQ del bus wet |
| Convoluzione e ibrido (v0.2, motori della specifica §5.4) | `ConvolutionNode`: convoluzione partizionata non uniforme a latenza zero (true stereo), IR sintetiche incorporate, analisi delle IR, modalità ibrida IR + coda FDN accordata; vedi [CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md) |
| Effect Interaction Matrix | `InteractionMatrix` (ZUEIM): grafo tra i nodi con analisi di stabilità, vedi [ROUTING.md](ROUTING.md) |
| Output Reconstruction Engine | dry/wet, larghezza M/S, EQ wet, guadagni, Cycle Guard e protezione d'uscita, meter |

### 2.1 Flusso del segnale

```
input ──► gain ──┬──────────────────────────────────────────────── dry ──┐
                 │                                                       │
                 ▼                                                       ▼
        ┌─────── grafo ZUEIM (valutato campione per campione) ───────┐   (+) ──► protezione ──► output
        │ EARLY·TAIL·DELAY·PING-PONG·CHORUS·FLANGER·DIFF·CONV (8 nodi) │    ▲
        │  mandate s_ij tra i nodi, ingresso → nodi, nodi → bus wet   │    │
        └────────────────────────────────────── bus wet ──► EQ ──► M/S ┘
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

Pianificato (roadmap): decay EQ multibanda accurato (EQ grafico per linea, Schlecht & Habets 2017;
filtri a due stadi), correzione tonale di Jot, decadimento multi-pendenza (gruppi di linee accoppiati),
curva temporale disegnabile.

## 4. Interfaccia

L'editor (`Source/Plugin/PluginEditor.*`) usa lo stesso linguaggio visivo di ZYGOTE COMP (tema,
look-and-feel, manopole, meter, barra preset): grafite scura, metallo sobrio, un colore d'accento per
ogni nodo. Tre display di analisi (DECAY, EARLY, GRAPH) mostrano viste del modello derivate dalla stessa
mappatura parametri → motore usata dal thread audio — non misure di una stanza fisica. I pannelli dei
moduli sono generati dalla tabella dei parametri; il pannello ROUTING contiene la matrice delle 72
mandate, gli interruttori degli 8 nodi, i preset di routing e il Cycle Guard. Il pannello CONVOLUTION
(v0.2) ha sorgente IR, caricamento file, cattura del riverbero corrente, modo, e un display dell'IR con
inviluppo, split ibrido, coda accordata e analisi (T30, EDT, T30 d'ottava, tempo di mixing, correlazione,
bound di guadagno).

## 5. Stato e preset

Lo stato dell'host è l'albero dei parametri JUCE con l'attributo `stateVersion`; i parametri assenti in
stati vecchi prendono il valore di default. I preset sono file JSON versionati (`zygote-reverb-preset`,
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
- Nessuna risposta all'impulso di terzi è inclusa: le 12 IR del nodo CONV sono generate dal codice
  (velvet noise). Per eventuali IR future valgono le regole di [RESEARCH.md](RESEARCH.md): solo IR
  proprie o con licenza verificata record per record (es. CC BY 4.0), mai IR catturate da unità
  hardware commerciali.
- Ogni release binaria è accompagnata dal sorgente completo corrispondente (tag Git) e da
  `THIRD_PARTY_NOTICES.md`.
