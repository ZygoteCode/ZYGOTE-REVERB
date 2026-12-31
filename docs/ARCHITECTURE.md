# ZYGOTE REVERB — Architettura

Questo documento descrive l'architettura del plug-in così come è implementata. Le equazioni sono in
[MATHEMATICAL_MODEL.md](MATHEMATICAL_MODEL.md); i dettagli per componente in
[WEAVE_THEORY.md](WEAVE_THEORY.md) (coda), [RING_THEORY.md](RING_THEORY.md) e [FDN_THEORY.md](FDN_THEORY.md) (code dei motori *Classic*), [ROUTING.md](ROUTING.md), [MODULATION.md](MODULATION.md),
[ALGORITHMS.md](ALGORITHMS.md), [CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md), [EQ.md](EQ.md),
[SMART.md](SMART.md), [CHARACTER.md](CHARACTER.md), [SPACE.md](SPACE.md), [ASSISTANT.md](ASSISTANT.md),
[PARAMETERS.md](PARAMETERS.md); il manuale per l'utente è [USER_MANUAL.md](USER_MANUAL.md) (inglese);
la base bibliografica in
[RESEARCH.md](RESEARCH.md).

## 1. Struttura del codice

| Livello | Cartella | Dipendenze | Contenuto |
|---|---|---|---|
| Libreria DSP | `Source/DSP` | nessuna (C++20 puro) | tutto il trattamento del segnale, i modelli d'algoritmo, la tabella dei parametri e la loro mappatura sul motore |
| Plug-in | `Source/Plugin`, `Source/GUI`, `Source/Presets` | JUCE 9 | adattamento host (parametri, tempo, stato, bypass), editor, preset |
| Strumenti | `Tools` | libreria DSP / plug-in | snapshot dell'interfaccia (parametri, pagina EQ, analisi della coda, finestre a comparsa) e riferimento dei controlli, rendering offline (anche con il nodo CONV), CPU, tabella dei parametri, host VST3 per misure alla pari con altri plug-in |
| Test | `Tests` | Catch2 | test unitari, di stabilità, di invarianza e real-time della libreria DSP; plug-in; i binari VST3, CLAP e LV2 costruiti, ciascuno in un host del suo formato |
| Misure | `Research/Python` | NumPy, SciPy | metriche ISO 3382, densità d'eco, correlazione (harness di misura) |

La libreria DSP non conosce JUCE: il plug-in, gli strumenti e i test compilano lo stesso codice, e la
mappatura parametri → motore è una funzione pura testabile senza host.

**Formati** (v0.5): VST3, CLAP (clap-juce-extensions), LV2, standalone. Sono involucri sullo stesso codice condiviso
(`zygote_reverb_plugin_shared`): processore, editor e preset sono compilati una volta e identici in tutti.

## 2. ZUSTE — ZYGOTE Unified Spatial & Temporal Engine

`ZusteEngine` (`Source/DSP/Engine/ZusteEngine.*`) è il motore. Le sei componenti richieste dalla
specifica corrispondono a queste parti del codice:

| Componente della specifica | Implementazione |
|---|---|
| Acoustic Field Engine | `LateNetwork`: `WeaveNetwork` (v0.7, memoria spettrale che decade, letta attraverso un rumore disegnato), `RingNetwork` (v0.6, anello di strati passa-tutto, 8–32 linee: *Classic 0.6*, *Shimmer*, *Decay Slopes*) o `FeedbackDelayNetwork` (FDN 4–32 linee: gli altri *Classic*); decadimento a tre bande con decay EQ, modulazione; preceduto da `AllpassDiffuser`; i sei modelli d'algoritmo (`AlgorithmModels`) ne fissano la struttura |
| Temporal Reflection Engine | pre-delay, `ImageSourceModel` (sorgenti immagine, due ricevitori) e `EarlyReflections` (multi-tap con assorbimento per ordine), offset early → coda calcolato dal tempo di mixing percettivo |
| Spatial Modulation Engine | `ChorusEngine`, `FlangerEngine`, modulazione delle linee dell'FDN, decorrelazione L/R delle uscite della rete, larghezza Mid/Side |
| Spectral Evolution Engine | decadimento per banda (T60 basse/medie/alte con crossover) e **decay EQ** (v0.3: 10 moltiplicatori d'ottava e 2 bande parametriche) realizzati dai filtri di attenuazione delle linee; **feedback EQ** e filtri nel loop di delay e ping-pong; smorzamento per ordine delle riflessioni; **EQ parametrici** per posizione (ingresso, early, late, delay, uscita) ed **EQ grafici** 10/15/31 bande (ingresso, uscita); modulation EQ di chorus e flanger; vedi [EQ.md](EQ.md) |
| Controlli intelligenti (v0.3, specifica §13) | `SmartProcessor`: ducking a banda piena (ingresso o bus sidechain), guardia dei transienti, de-esser del feed, tamer dei medio-bassi e damping adattivo sul bus wet; `analyseTail` + `TailAnalyzer`: analisi delle risonanze della coda fuori dal thread audio; vedi [SMART.md](SMART.md) |
| Convoluzione e ibrido (v0.2, motori della specifica §5.4) | `ConvolutionNode`: convoluzione partizionata non uniforme a latenza zero (true stereo), IR sintetiche incorporate, analisi delle IR, modalità ibrida IR + coda FDN accordata; vedi [CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md) |
| Effect Interaction Matrix | `InteractionMatrix` (ZUEIM): grafo tra i nodi con analisi di stabilità, vedi [ROUTING.md](ROUTING.md) |
| Ascolto fuori linea (v0.7) | `DSP/Analysis/Space` (Prendi lo spazio), `Advisor` e `TasteFinder` (assistente), `Rehearsal` (il motore che si prova da solo): su fili in sottofondo di `SpaceTaker` e `AssistantSession`, mai sul thread audio; `Audition` mette le regolazioni in prova fra le manopole e il motore, senza lock e senza muovere un parametro; vedi [SPACE.md](SPACE.md) e [ASSISTANT.md](ASSISTANT.md) |
| Carattere (v0.5) | `VintageConverter` attorno ai nodi EARLY e TAIL, `ReverbGate` sul bus wet; vedi [CHARACTER.md](CHARACTER.md) |
| Output Reconstruction Engine | dry/wet, larghezza M/S, bassi in mono, EQ wet, guadagni, Cycle Guard e protezione d'uscita, meter |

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
        └── bus wet ─► low/high cut ─► tamer / damping ─► EQ uscita (grafico, par.) ─► gate ─► ducking wet ─► M/S ─► bassi mono ┘
                                         chiave del ducking: ingresso o bus sidechain
```

Ogni nodo è valutato una volta per campione, nell'ordine dell'enumerazione `Node`. Un arco verso un
nodo già valutato in quel campione ("arco di ritorno") porta un campione di ritardo: così qualunque
grafo, cicli compresi, è causale e produce esattamente lo stesso segnale per qualunque dimensione di
blocco dell'host (verificato dai test).

Il **pre-delay** sta all'ingresso di EARLY e di TAIL. Ciò che EARLY manda a TAIL lo ha già preso: nel motore *Current* entra nella
coda con il solo scarto fra riflessioni e coda. Fino alla v0.4 (e nei *Classic*) lo prendeva due volte: con 250 ms di pre-delay e un
decadimento di 1,2 s la coda ripartiva dopo mezzo secondo, fino a 4 dB in più.

### 2.2 Contratto real-time

- Nessuna allocazione, lock, I/O o logging nel callback audio: tutte le linee di ritardo sono allocate
  in `prepare()`. I test contano le allocazioni durante `process()` e `setSettings()` (devono essere 0).
- Stato ricorsivo in doppia precisione; flush-to-zero/denormals-are-zero attivi durante il processing.
- Nessun controllo fa scattare il suono (§2.8): livelli, mandate, on/off dei nodi, pre-delay, EQ, rete, riflessioni e modulazioni passano da un
  valore all'altro con curve a due o tre derivate continue.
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

Il parametro *Sound Engine* sceglie fra **Current**, **Classic 0.6**, **Classic 0.5**, **Classic 0.4** e **Classic 0.3**. Ogni Classic conserva struttura della
rete, riflessioni, attacco della coda, EQ e modalità ibrida della sua versione. Le sessioni si caricano con il motore che le ha
salvate: `stateVersion` 1 → Classic 0.3, 2 → Classic 0.4, 3 → Classic 0.5, 4 → Classic 0.6, 5 → Current; lo stesso vale per lo `schemaVersion` dei preset
utente e per lo slot inattivo di A/B. Un parametro che manca in uno stato vecchio prende il valore predefinito **di allora**
(`earlierDefault`: *Wall Diffusion* 0 % e riflessioni → coda 30 % fino alla v0.5).

*Classic 0.6* è **identico al bit** alla v0.6.0: 84 preset e 60 regolazioni casuali resi con il programma pubblicato e con quello attuale.

*Classic 0.5* è **identico al bit** alla v0.5.0 a controlli fermi: 335 preset e 160 regolazioni casuali resi con il programma di allora e
con quello attuale. Unica differenza voluta, in tutti i motori: *Bass Mono* al 100 %, il cui livello di miscela oscillava fra 1 e 0,999 a ogni campione
(errore a −66 dB), ora è esatto.

*Classic 0.4* è **identico al bit** alla v0.4.0: uno script rende i 281 preset della v0.4.0 con il programma di allora e con
quello attuale e confronta i campioni, a ogni passo della v0.5. *Classic 0.3* differisce dalla v0.3 solo nei segni fissi delle
uscite della rete (FDN_THEORY §2). Le funzioni nuove hanno valori predefiniti neutri.

### 2.5 Spegnere senza carichi improvvisi (v0.4)

Le memorie dei nodi sono grandi (23 MB a 48 kHz, 92 MB a 192 kHz con tutto acceso): azzerarle in un colpo dura
2–10 ms, più di un blocco breve. Un nodo spento, o tutto il motore in bypass, tace subito e viene azzerato a
fette di 2 kB per campione (`SlicedClear.h`); può suonare di nuovo appena è pulito, al più tardi un quarto di
secondo dopo a 48 kHz. Fino alla v0.3 l'azzeramento era intero e poteva far saltare l'audio con blocchi brevi.

### 2.6 Un solo percorso audio (v0.5)

`ZygoteReverbProcessor::processBlock` è lo stesso per stereo e surround, nell'ordine: blocchi più lunghi di quelli annunciati
divisi → copia del sidechain → copia mono → posizione dell'host → picchi → lettura dei parametri e MIDI (anche in bypass e a
riposo) → bypass → A/B Morph → matrice di modulazione → consegna dell'IR → riposo → mappatura → rendering → dissolvenza del
bypass → meter.

**Riposo sul silenzio.** Il motore smette di girare (0 % di CPU) quando l'ingresso è sotto −120 dBFS da più di `1,85·T + 0,25 s`
(T = stima della coda a −60 dB, IR compresa) e l'uscita sta sotto −120 dBFS da 100 ms. Se gli effetti si alimentano a vicenda, fra un
giro e l'altro l'uscita può tacere: allora ai 100 ms si aggiunge il tempo più lungo che un suono può impiegare ad attraversare
tutti i nodi (`longestTransitSeconds`). Il primo campione sopra la soglia lo
risveglia nello stesso blocco. Non riposa mai con un freeze tenuto, mentre un controllo si muove o mentre suona un sidechain che
comanda il ducking. Con un decadimento modulato conta la stima più lunga vista da quando l'ingresso tace.

**`reset()`** (stop o salto dell'host): code vuote, nessuna nota o controller MIDI, LFO dall'inizio, livellamenti già arrivati. Il
bypass dell'host (`processBlockBypassed`) sfuma come il pulsante.

**Surround** fino a 9.1.6 (VST3; CLAP e LV2 sono stereo). Il motore gira una volta su un downmix stereo; il dry resta nel suo diffusore; davanti a sinistra e a
destra va il wet così com'è, agli altri il wet del loro lato attraverso un decorrelatore proprio (6 allpass, ritardi primi da 2 a
23 ms). L'LFE non riceve riverbero. Nessuna latenza aggiunta. È un motore stereo decorrelato, non un riverbero per diffusore.

### 2.8 Transizioni (v0.6)

Una curva che parte con uno spigolo aggiunge spettro a ciò che scala. Residuo sopra 6 kHz di un tono di 1 kHz che scende di 6 dB (misura del
banco, fondo −128 dB): salto −36 dB; rampa di 30 ms −94; un passa-basso da 20 ms (il livellamento usato fino alla v0.5) −90; smoothstep −127; le forme
usate qui, il fondo. Sono poche e comuni a tutto il motore (`Core/Smoothing.h`, `Core/MathUtils.h`):

| Forma | Uso |
|---|---|
| `softStep` `t⁴(35 − 84t + 70t² − 20t³)`, tre derivate continue | dissolvenze fra due configurazioni complete (rete, EQ, filtri, riflessioni, tempi di delay) |
| `SoftSmoother`, quattro passa-basso uguali in serie | livelli, mandate, soglie, frequenze che scivolano |
| `SoftSwitch`, corsa di durata fissa lungo `softStep` | nodi e funzioni accesi e spenti; `lead()` fa salire l'ingresso prima dell'uscita |
| `FadingTap`, vecchio e nuovo posto in dissolvenza; un passo fino a 2 ms scivola in 50 ms | pre-delay (prima scivolava sempre, piegando l'intonazione) |
| `FadeCourse`, durata di una dissolvenza: 30 ms se il cambio è isolato, il tempo fra un cambio e l'altro se continuano | EQ e tagli sotto una modulazione |
| `LoopGain`, feedback ammesso campione per campione mentre il percorso cambia | delay e ping-pong ([MODULATION.md](MODULATION.md) §3) |
| `SignalFollower`, un passa-basso | solo segnali di controllo che seguono il suono (guadagno del ducking dei *Classic*) |

Una regolazione che cambia di più non fa muovere coefficienti: si costruisce il risultato finito e si passa dall'uscita vecchia alla nuova. Un cambio
durante una dissolvenza ne aspetta la fine. Tutto avviene a campioni fissi: anche la rete che subentra quando cambia *Sound Engine* è cercata ogni 64
campioni dal cambio in poi, non a ogni blocco dell'host. Ciò che è regolato prima del primo campione vale da subito, senza dissolvenza. Risultato, un salto di ogni parametro con un tono ([VALIDATION.md](VALIDATION.md) §10): 1478 salti su
1488 sotto −100 dB; tre degli altri sono la protezione d'uscita che lavora a +24 dB, sette stanno fra −93 e −100 dB.

I motori *Classic* hanno le stesse transizioni, tranne dove cambierebbero il suono a controlli fermi (gate, tagli dinamici, reverse).

### 2.7 Annulla, A/B e morphing (v0.5)

`EditHistory` (lo stesso componente di ZYGOTE COMP) registra i gesti: un passo è un gesto, o un'azione composta racchiusa in
`OneUndoStep` (preset, preset di routing, decadimento disegnato, FLAT, IR caricata, proposta dell'assistente). Con ogni passo e
con ogni slot viaggia un contesto: nome del preset e file dell'IR. Gesti sugli stessi controlli a meno di mezzo secondo (gli scatti
della rotella) sono un passo solo. L'automazione dell'host non è mai un passo. Lo slot inattivo di A/B è salvato con la sessione e arriva al thread audio sotto uno spin lock che il
thread audio prova soltanto; il morphing muove ogni controllo continuo lungo il proprio intervallo e scatta a metà per scelte e
interruttori. L'IR, che si costruisce fuori dal thread audio, cambia una volta sola, a metà. Un controller MIDI comanda il morphing
finché il controllo sullo schermo non si muove.

## 3. ZAEA — ZYGOTE Acoustic Evolution Architecture

ZAEA è la parte che governa come il suono evolve nel tempo e nella frequenza. Stato attuale (v0.1):

- **Decadimento dipendente dalla frequenza** — T60 per tre bande, implementato nei filtri di
  attenuazione di ogni linea della rete (non come EQ d'uscita): ogni linea perde 60·m/(fs·T60(f)) dB per
  passaggio. Il display "DECAY" mostra la curva T60(f) calcolata dalla risposta effettiva di quei filtri.
- **Evoluzione spettrale della coda** — conseguenza diretta di T60 diversi per banda: con T60 alti più
  brevi la coda si scurisce mentre decade (la specifica lo chiede espressamente "non con un EQ finale").
- **Fasi del decadimento** — riflessioni iniziali (sorgenti immagine) → crescita di densità (diffusione
  allpass in ingresso, modelli con linee corte) → coda (FDN). La finestra delle riflessioni e l'attacco
  della coda derivano dal tempo di mixing percettivo di Lindau et al. (JAES 2012).
- **Densità** — nella v0.6 da 1,4 a 5,4 modi per hertz secondo modello e dimensione, qualunque sia il decadimento; nei motori *Classic* il numero
  di linee sale con la regola di Schroeder (Σm ≥ 0,15·T60·fs).

- **Decay EQ (v0.3)** — sopra il decadimento a tre bande, 10 moltiplicatori di T60 d'ottava e 2 bande
  parametriche: per ogni linea un secondo stadio di 10 bell d'ottava (guadagni ai minimi quadrati sulla
  matrice d'interazione) più 2 bell, con guardia di contrattività; il display EQ ne mostra il
  moltiplicatore effettivo ([EQ.md](EQ.md) §5).

- **Pendenze (v0.4)** — fino a tre velocità di decadimento contemporanee (gruppi di linee), con la curva
  disegnabile nel pannello SHAPE ([FDN_THEORY.md](FDN_THEORY.md) §9).

- **v0.5** — bande di decadimento in dB/s, correzione tonale di Jot, Adaptive Decay (il damping adattivo agisce sul tempo di
  decadimento), movimento della coda senza Doppler, densità modale di un modo per hertz ([EQ.md](EQ.md) §5.1,
  [FDN_THEORY.md](FDN_THEORY.md) §11, [SMART.md](SMART.md) §5.1).

- **v0.6** — la coda è un anello di strati passa-tutto: tutti i modi suonano ugualmente forti e la perdita è divisa fra linee e memorie dei
  passa-tutto, così ogni banda svanisce regolare come il rumore ([RING_THEORY.md](RING_THEORY.md)).

- **v0.7** — la coda non emerge più da una rete: è una sequenza stereo *disegnata* (livello fermo in ogni banda, nessuna ripetizione, stesso
  riverbero per ogni nota tenuta), suonata da una memoria spettrale che decade da sola, bin per bin ([WEAVE_THEORY.md](WEAVE_THEORY.md)).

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
contiene le pendenze del decadimento con la curva disegnabile, lo shimmer e, dalla v0.5, gate e convertitori d'epoca. Il pannello CONVOLUTION
(v0.2) ha sorgente IR, morphing verso una seconda IR e controlli della molla (v0.4), caricamento file, cattura del riverbero corrente, modo, e un display dell'IR con
inviluppo, split ibrido, coda accordata e analisi (T30, EDT, T30 d'ottava, tempo di mixing, correlazione,
bound di guadagno).

Nella v0.5: finestra ridimensionabile dal 70 al 200 % (disposta a 1200 × 800 e scalata, quindi sempre nitida), display SPECTRUM,
misuratori di correlazione, pannello MOD, editor grafico del routing, ricerca nei preset e nelle IR, assistente. Tasto destro su un
controllo: valore predefinito, modulazione, menu dell'host. Le finestre a comparsa sono figlie dell'editor: ne prendono stile e
scala e spariscono con lui.

## 5. Stato e preset

Lo stato dell'host è l'albero dei parametri JUCE con l'attributo `stateVersion` (5 dalla v0.7); i
parametri assenti in stati vecchi prendono il valore di default, tranne `engine` (§2.4). Con lo stato si salvano lo slot A/B
inattivo, la scala della finestra, Wet Lock e il modo dell'analisi continua. I preset sono file JSON versionati (`zygote-reverb-preset`,
vedi [PRESETS.md](PRESETS.md)); bypass, Cycle Guard e protezione d'uscita sono impostazioni di sessione
che i preset non salvano né applicano. Il percorso del file IR dell'utente è un attributo dello stato
(`convIrFile`) e, nei preset utente con sorgente "User IR File", il campo `irFile`.

## 6. Licenze

- ZYGOTE REVERB: **GNU AGPL-3.0-only** (file `LICENSE`).
- JUCE 9.0.7: usato con l'opzione AGPLv3 (doppia licenza AGPLv3 / EULA commerciale JUCE 9).
- VST3 SDK 3.8 (incluso in JUCE): licenza MIT.
- clap-juce-extensions, CLAP e clap-helpers: MIT. LV2 e le librerie lilv/serd/sord/sratom incluse in JUCE: ISC.
- Catch2 3.16.1: BSL-1.0 (solo test). NumPy/SciPy/Matplotlib: licenze permissive (solo strumenti di
  misura, non distribuiti nel plug-in).
- FFT: implementazione propria (nessuna dipendenza esterna); FFTW (GPL) deliberatamente evitata.
- Nessuna risposta all'impulso di terzi è inclusa: le IR del nodo CONV sono generate dal codice (velvet
  noise, molla, piastra, stanza). Per eventuali IR future valgono le regole di [RESEARCH.md](RESEARCH.md): solo IR
  proprie o con licenza verificata record per record (es. CC BY 4.0), mai IR catturate da unità
  hardware commerciali.
- Ogni release binaria è accompagnata dal sorgente completo corrispondente (tag Git) e da
  `THIRD_PARTY_NOTICES.md`.
