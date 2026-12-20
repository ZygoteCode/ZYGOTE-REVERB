# ZYGOTE REVERB — Roadmap di sviluppo

Milestone dalla specifica di progetto (sezione 20). Stato aggiornato a ogni chunk; i dettagli di ogni
passo sono in [DEVELOPMENT_LOG.md](DEVELOPMENT_LOG.md).

| Milestone | Contenuto | Stato |
|---|---|---|
| M1 — Research | concorrenti, letteratura scientifica, lamentele utenti, licenze, architetture, modello matematico | **fatto** (6 filoni, sintesi in RESEARCH.md) |
| M2 — DSP Foundation | delay line, ritardo frazionario, filtri, smoothing, FFT, gestione buffer | **fatto** |
| M3 — Algorithmic Reverb | FDN, allpass, diffusione, early reflections, coda, damping | **fatto** (6 modelli, validati) |
| M4 — Spectral Evolution | decay EQ, feedback EQ, EQ early/late, damping spettrale | parziale: decay EQ a 3 bande, filtri di feedback, smorzamento per ordine, EQ wet |
| M5 — Convolution | caricamento IR, convoluzione partizionata, IR stereo e true stereo, ibrido | progettato (CONVOLUTION_ENGINE.md), FFT pronta |
| M6 — Delay & Modulation | delay, ping-pong, chorus, flanger, motore di modulazione | **fatto** |
| M7 — Unified Routing | ZUEIM, grafo di elaborazione, feedback, analisi di stabilità | **fatto** (matrice 56 mandate, analisi del piccolo guadagno, Cycle Guard) |
| M8 — Intelligent Processing | ducking, preservazione transienti, damping adattivo, gestione coda, analisi spaziale | parziale: ducking del delay, metering di correlazione |
| M9 — GUI | display principale, EQ, decay map, editor del grafo, pannelli, metering (stile ZYGOTE) | **fatto** per v0.1 (display DECAY/EARLY/GRAPH, matrice di routing); editor EQ unificato da fare |
| M10 — Presets | libreria di fabbrica (obiettivo 250), preset di routing, validazione, metadati, versioni | 182 preset validati e misurati + 8 preset di routing |
| M11 — Benchmark | test DSP e scientifici, CPU, latenza, stabilità, protocollo d'ascolto comparativo | **fatto** per v0.1 (VALIDATION.md); ascolto comparativo da fare |
| M12 — Release | VST3, test in DAW, documentazione, build di release, test di regressione | **v0.1.0 pubblicata**; test nelle DAW dell'utente da fare |

## Piano di rilascio

- **v0.1.0** — primo plug-in utilizzabile: riverbero algoritmico FDN con early reflections e decay EQ,
  delay/ping-pong/chorus/flanger, matrice ZUEIM con analisi di stabilità, GUI in stile ZYGOTE, prima
  libreria di preset validati.
- **v0.2.0** — motore di convoluzione (IR mono/stereo/true stereo), modalità ibrida, analisi IR.
- **v0.3.0 e successive** — editor grafico del grafo, EQ grafici/parametrici completi con display unificato,
  funzioni intelligenti, libreria completa di 250 preset.

Ogni rilascio è una release GitHub normale (non pre-release) con changelog in inglese e VST3.

## Indicazioni della ricerca per le prossime versioni

Dalla sintesi in [RESEARCH.md](RESEARCH.md), in ordine di priorità:

1. **Densità per struttura invece che per modulazione** (ringing e modulazione udibile hanno la stessa
   radice): diffusione velvet-noise in ingresso/uscita, FDN con scattering (matrici di feedback con
   ritardi), variazione nel tempo con rotazioni di Givens lossless (nessun effetto Doppler); la modulazione
   dei ritardi resta uno strato separato, dichiarato in cents.
2. **Decay EQ accurato**: filtro a due stadi (prefiltro a shelf + EQ grafico entro ±12 dB) per linea e
   correzione tonale di Jot, per raggiungere il JND del 5 % su T60 in tutte le bande.
3. **Convoluzione e ibrido** (v0.2): motore a partizioni non uniformi con true stereo e scambio atomico
   dei percorsi, ibrido con corrispondenza EDR, morphing dichiarato come "IR progettata".
4. **Delay**: legge di cambio del tempo selezionabile (tape/jump/hold), opzione Lagrange-3.
5. **Spazialità delle prime riflessioni** nelle sale grandi (IACC early alto misurato in VALIDATION.md).
6. **Esperimenti consigliati prima delle scelte successive**: soglie 3-AFC sull'udibilità della
   modulazione nella coda; verifica d'ascolto stereo dell'attacco della coda basato sul tempo di mixing;
   benchmark delle partizioni non uniformi sulle CPU bersaglio.
