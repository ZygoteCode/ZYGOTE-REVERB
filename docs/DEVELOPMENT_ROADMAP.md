# ZYGOTE REVERB — Roadmap di sviluppo

Milestone dalla specifica di progetto (sezione 20). Stato aggiornato a ogni chunk; i dettagli di ogni
passo sono in [DEVELOPMENT_LOG.md](DEVELOPMENT_LOG.md).

| Milestone | Contenuto | Stato |
|---|---|---|
| M1 — Research | concorrenti, letteratura scientifica, lamentele utenti, licenze, architetture, modello matematico | **fatto** (6 filoni, sintesi in RESEARCH.md) |
| M2 — DSP Foundation | delay line, ritardo frazionario, filtri, smoothing, FFT, gestione buffer | **fatto** |
| M3 — Algorithmic Reverb | FDN, allpass, diffusione, early reflections, coda, damping | **fatto** (6 modelli, validati; v0.4: scattering, prese multiple, interpolatore passivo, pendenze, shimmer, quattro modi di freeze) |
| M4 — Spectral Evolution | decay EQ, feedback EQ, EQ early/late, damping spettrale | **fatto** (v0.3: decay EQ grafico e parametrico per linea, feedback EQ, EQ parametrici per posizione, EQ grafici 10/15/31 bande, modulation EQ, damping adattivo; v0.4: bande matched, decay EQ entro il 4 % sul suono renderizzato e progettato a passi); bande decay in dB/s da fare |
| M5 — Convolution | caricamento IR, convoluzione partizionata, IR stereo e true stereo, ibrido | **fatto** (v0.2: latenza zero, true stereo, 12 IR sintetiche, analisi IR, ibrido, cattura; v0.4: segmento lungo per frequenza, molla, morphing, aggancio ibrido in dieci bande) |
| M6 — Delay & Modulation | delay, ping-pong, chorus, flanger, motore di modulazione | **fatto** (v0.4: delay al contrario, cinque leggi di cambio del tempo) |
| M7 — Unified Routing | ZUEIM, grafo di elaborazione, feedback, analisi di stabilità | **fatto** (8 nodi, matrice 72 mandate, analisi del piccolo guadagno, Cycle Guard) |
| M8 — Intelligent Processing | ducking, preservazione transienti, damping adattivo, gestione coda, analisi spaziale | **fatto** per v0.3 (ducking con sidechain, guardia dei transienti, chiarezza vocale, damping adattivo, analisi delle risonanze della coda, Freeze Modulation; v0.4: analisi continua sulla regolazione e sulle code suonate, convoluzione compresa); decadimento adattivo da fare |
| M9 — GUI | display principale, EQ, decay map, editor del grafo, pannelli, metering (stile ZYGOTE) | **fatto** per v0.3 (display DECAY/EARLY/GRAPH/EQ, editor EQ unificato con drag and drop, pannelli EQ e SMART, matrice di routing, pannello CONVOLUTION; v0.4: pannello SHAPE con decadimento disegnabile); editor grafico del grafo da fare |
| M10 — Presets | libreria di fabbrica (obiettivo 250), preset di routing, validazione, metadati, versioni | **281 preset** validati e misurati (31 sulle funzioni della v0.4) + 10 preset di routing |
| M11 — Benchmark | test DSP e scientifici, CPU, latenza, stabilità, protocollo d'ascolto comparativo | **fatto** (VALIDATION.md, rifatto per la v0.4 con confronto v0.3 → v0.4); ascolto comparativo da fare |
| M12 — Release | VST3, test in DAW, documentazione, build di release, test di regressione | **v0.1.0 – v0.4.0 pubblicate**; test nelle DAW dell'utente da fare |

## Piano di rilascio

- **v0.1.0** — primo plug-in utilizzabile: riverbero algoritmico FDN con early reflections e decay EQ,
  delay/ping-pong/chorus/flanger, matrice ZUEIM con analisi di stabilità, GUI in stile ZYGOTE, prima
  libreria di preset validati.
- **v0.2.0** — motore di convoluzione (IR mono/stereo/true stereo), modalità ibrida, analisi IR. *Fatto.*
- **v0.3.0** — sistema EQ completo (parametrici per posizione, grafici 10/15/31 bande, decay EQ grafico e
  parametrico, feedback EQ, modulation EQ) con display unificato, controlli intelligenti con bus
  sidechain, analisi delle risonanze della coda, libreria di 250 preset. *Fatto.*
- **v0.4.0** — motore nuovo (coda più densa senza modulazione, attacco più rapido, riflessioni larghe,
  decay EQ preciso, filtri matched) con il vecchio disponibile come *Classic 0.3*; pendenze disegnabili,
  shimmer, molla, delay al contrario, leggi di cambio del tempo, modi di freeze, morphing di IR, analisi
  continua della coda; metà CPU; correzione di quattro difetti della v0.3.0. *Fatto.*
- **Successive** — editor grafico del grafo con nodi duplicabili, finestra ridimensionabile, undo e
  confronto A/B, analizzatore di spettro, ricerca nei preset, bande decay in dB/s, prova con pluginval e
  nelle DAW, test d'ascolto, installer, firma, macOS.

Ogni rilascio è una release GitHub normale (non pre-release) con changelog in inglese e VST3.

## Indicazioni della ricerca per le prossime versioni

Dalla sintesi in [RESEARCH.md](RESEARCH.md), in ordine di priorità:

1. **Densità per struttura** (fatto in v0.4 con scattering e prese multiple). Resta possibile la variazione
   nel tempo con rotazioni di Givens lossless, senza effetto Doppler; la modulazione dei ritardi resta
   uno strato separato, da dichiarare in cents.
2. **Decay EQ accurato** (fatto in v0.4, entro il JND del 5 % sul suono renderizzato). Resta la correzione
   tonale di Jot come opzione.
3. **Convoluzione e ibrido** (fatto in v0.2 e v0.4). Restano: troncamento di Lundeby nell'analisi, calo di
   1–3 dB nei primi 10 ms della coda ibrida.
4. **Delay**: opzione Lagrange-3.
5. **Prime riflessioni**: ricevitori direzionali (oggi due omnidirezionali distanziati), diffusione delle
   pareti.
6. **Esperimenti consigliati prima delle scelte successive**: soglie 3-AFC sull'udibilità della
   modulazione nella coda; verifica d'ascolto stereo dell'attacco della coda basato sul tempo di mixing;
   benchmark delle partizioni non uniformi sulle CPU bersaglio.
