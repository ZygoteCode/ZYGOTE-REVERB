# ZYGOTE REVERB — Roadmap di sviluppo

Milestone dalla specifica di progetto (sezione 20). Stato aggiornato a ogni chunk; i dettagli di ogni
passo sono in [DEVELOPMENT_LOG.md](DEVELOPMENT_LOG.md).

| Milestone | Contenuto | Stato |
|---|---|---|
| M1 — Research | concorrenti, letteratura scientifica, lamentele utenti, licenze, architetture, modello matematico | **fatto** (6 filoni, sintesi in RESEARCH.md) |
| M2 — DSP Foundation | delay line, ritardo frazionario, filtri, smoothing, FFT, gestione buffer | **fatto** |
| M3 — Algorithmic Reverb | FDN, allpass, diffusione, early reflections, coda, damping | **fatto** (6 modelli, validati; v0.4: scattering, prese multiple, interpolatore passivo, pendenze, shimmer, quattro modi di freeze; v0.6: anello di strati passa-tutto, regolare come il rumore; v0.7: coda tessuta, tre o quattro volte più regolare del rumore) |
| M4 — Spectral Evolution | decay EQ, feedback EQ, EQ early/late, damping spettrale | **fatto** (v0.3: decay EQ grafico e parametrico per linea, feedback EQ, EQ parametrici per posizione, EQ grafici 10/15/31 bande, modulation EQ, damping adattivo; v0.4: bande matched, decay EQ entro il 4 % sul suono renderizzato e progettato a passi; v0.5: bande in dB/s, correzione tonale, Adaptive Decay, EQ grafico entro 0,35 dB a ±18 dB) |
| M5 — Convolution | caricamento IR, convoluzione partizionata, IR stereo e true stereo, ibrido | **fatto** (v0.2: latenza zero, true stereo, 12 IR sintetiche, analisi IR, ibrido, cattura; v0.4: segmento lungo per frequenza, molla, morphing, aggancio ibrido in dieci bande; v0.5: aggancio senza calo, piastra e stanza da leggi fisiche, Lundeby, accordo del riverbero all'IR, browser) |
| M6 — Delay & Modulation | delay, ping-pong, chorus, flanger, motore di modulazione | **fatto** (v0.4: delay al contrario, cinque leggi di cambio del tempo; v0.5: ripetizioni intonate, Lagrange, matrice di modulazione con due LFO e inviluppo) |
| M7 — Unified Routing | ZUEIM, grafo di elaborazione, feedback, analisi di stabilità | **fatto** (8 nodi, matrice 72 mandate, analisi del piccolo guadagno, Cycle Guard) |
| M8 — Intelligent Processing | ducking, preservazione transienti, damping adattivo, gestione coda, analisi spaziale | **fatto** per v0.3 (ducking con sidechain, guardia dei transienti, chiarezza vocale, damping adattivo, analisi delle risonanze della coda, Freeze Modulation; v0.4: analisi continua sulla regolazione e sulle code suonate, convoluzione compresa; v0.5: decadimento adattivo, assistente) |
| M9 — GUI | display principale, EQ, decay map, editor del grafo, pannelli, metering (stile ZYGOTE) | **fatto** per v0.3 (display DECAY/EARLY/GRAPH/EQ, editor EQ unificato con drag and drop, pannelli EQ e SMART, matrice di routing, pannello CONVOLUTION; v0.4: pannello SHAPE con decadimento disegnabile; v0.5: finestra ridimensionabile, editor grafico del grafo, spettro, correlazione, annulla e A/B, ricerca, menu contestuale) |
| M10 — Presets | libreria di fabbrica (obiettivo 250), preset di routing, validazione, metadati, versioni | **335 preset** validati e misurati (54 sulle funzioni della v0.5; nella v0.6 tutti sul motore nuovo, livelli rimisurati) + 10 preset di routing |
| M11 — Benchmark | test DSP e scientifici, CPU, latenza, stabilità, protocollo d'ascolto comparativo | **fatto** (VALIDATION.md; v0.5: banco di misura alla pari con altri plug-in, `Tools/BenchHost`; v0.6: uniformità nel tempo e ripetizione a tono tolto); ascolto comparativo da fare |
| M12 — Release | VST3, test in DAW, documentazione, build di release, test di regressione | **v0.1.0 – v0.6.0 pubblicate** (VST3, CLAP, LV2, standalone, manuale in inglese); test nelle DAW dell'utente da fare |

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
- **v0.5.0** — coda senza risonanze metalliche, movimento senza Doppler, correzione tonale, microfoni e pareti
  diffondenti, bande in dB/s e Adaptive Decay, aggancio ibrido senza calo; convertitori d'epoca, gate, piastra e stanza da
  leggi fisiche; matrice di modulazione, MIDI, A/B con morphing, annulla, surround fino a 9.1.6, assistente, editor grafico
  del routing, ricerca, spettro, finestra ridimensionabile, riposo sul silenzio; CLAP e LV2; manuale in inglese; confronto
  misurato con altri prodotti. *Fatto.*
- **v0.6.0** — coda nuova (anello di strati passa-tutto) regolare e densa come il rumore in ogni modello, con meno operazioni della v0.5; ogni
  controllo si muove senza click; pareti che diffondono; *Classic 0.5* identico al bit. *Fatto.*
- **v0.7.0** — coda disegnata e suonata da una memoria che decade, più ferma del rumore; *Prendi lo spazio*: riverbero, delay, ping-pong, chorus e flanger da una registrazione alle manopole; assistente che calcola e poi
  chiede; chorus classico; *Classic 0.6* identico al bit.
- **Successive** — test d'ascolto con protocollo, prova con pluginval e nelle DAW, installer, firma dei binari, macOS (AU),
  riverbero indipendente per diffusore nel surround.

**Candidati per la prossima versione**, da due studi su carta del 26/12/2026. Niente è deciso né scritto in codice; prima vengono le prove senza training elencate in ciascuno, a computer libero e con il sì del titolare.

| Candidato | Studio | Serve una rete? |
|---|---|---|
| Misure della coda che non dipendono da colore e caso | [EVEN_TAIL_STUDY.md](EVEN_TAIL_STUDY.md) §9 | no: *fatto (v0.7)* |
| Coda calcolata: una risposta più regolare del rumore | §6 | no: *fatto (v0.7), dal vivo e nel motore principale* |
| Prese bianche nell'anello | §5 | no: superato dalla coda calcolata |
| Ogni nota tenuta riceve lo stesso riverbero | §8 | no: *fatto (v0.7)* |
| Voce senza la sua stanza e senza rumore sulla mandata | [NEURAL_STUDY.md](NEURAL_STUDY.md) §5.2 | sì, già addestrata in ZYGOTE REPAIR |
| Prendere lo spazio da una registrazione | §4 | una rete minuscola, facoltativa: *fatto (v0.7)*, [SPACE.md](SPACE.md) |
| Assistente che calcola, con poche scelte A/B | §6 | no: *fatto (v0.7)*, [ASSISTANT.md](ASSISTANT.md) |

Ogni rilascio è una release GitHub normale (non pre-release) con changelog in inglese e VST3.

## Indicazioni della ricerca ancora aperte

Densità per struttura, colore della coda, decay EQ, convoluzione, delay e prime riflessioni sono realizzati (v0.4 – v0.6). Restano da
[RESEARCH.md](RESEARCH.md):

1. **Esperimenti d'ascolto** prima di altre scelte: soglie 3-AFC sull'udibilità della modulazione e di *Motion* nella coda;
   attacco della coda basato sul tempo di mixing in ascolto stereo; differenza percepita fra i motori.
2. **Revisione legale** delle voci segnalate nel documento di ricerca prima di un uso commerciale.
3. **Riverbero per diffusore** nel surround, oggi un motore stereo decorrelato.
