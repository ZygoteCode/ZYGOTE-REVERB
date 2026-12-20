# ZYGOTE REVERB — Roadmap di sviluppo

Milestone dalla specifica di progetto (sezione 20). Stato aggiornato a ogni chunk; i dettagli di ogni
passo sono in [DEVELOPMENT_LOG.md](DEVELOPMENT_LOG.md).

| Milestone | Contenuto | Stato |
|---|---|---|
| M1 — Research | concorrenti, letteratura scientifica, lamentele utenti, licenze, architetture, modello matematico | in corso (6 filoni di ricerca paralleli) |
| M2 — DSP Foundation | delay line, ritardo frazionario, filtri, smoothing, FFT, gestione buffer | **fatto** (15 test) |
| M3 — Algorithmic Reverb | FDN, allpass, diffusione, early reflections, coda, damping | da fare |
| M4 — Spectral Evolution | decay EQ, feedback EQ, EQ early/late, damping spettrale | da fare |
| M5 — Convolution | caricamento IR, convoluzione partizionata, IR stereo e true stereo, ibrido | da fare |
| M6 — Delay & Modulation | delay, ping-pong, chorus, flanger, motore di modulazione | da fare |
| M7 — Unified Routing | ZUEIM, grafo di elaborazione, feedback, analisi di stabilità | da fare |
| M8 — Intelligent Processing | ducking, preservazione transienti, damping adattivo, gestione coda, analisi spaziale | da fare |
| M9 — GUI | display principale, EQ, decay map, editor del grafo, pannelli, metering (stile ZYGOTE) | da fare |
| M10 — Presets | libreria di fabbrica (obiettivo 250), preset di routing, validazione, metadati, versioni | da fare |
| M11 — Benchmark | test DSP e scientifici, CPU, latenza, stabilità, protocollo d'ascolto comparativo | da fare |
| M12 — Release | VST3, test in DAW, documentazione, build di release, test di regressione | da fare |

## Piano di rilascio

- **v0.1.0** — primo plug-in utilizzabile: riverbero algoritmico FDN con early reflections e decay EQ,
  delay/ping-pong/chorus/flanger, matrice ZUEIM con analisi di stabilità, GUI in stile ZYGOTE, prima
  libreria di preset validati.
- **v0.2.0** — motore di convoluzione (IR mono/stereo/true stereo), modalità ibrida, analisi IR.
- **v0.3.0 e successive** — editor grafico del grafo, EQ grafici/parametrici completi con display unificato,
  funzioni intelligenti, libreria completa di 250 preset.

Ogni rilascio è una release GitHub normale (non pre-release) con changelog in inglese e VST3.
