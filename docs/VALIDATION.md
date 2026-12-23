# ZYGOTE REVERB — Rapporto di validazione (v0.6.0)

Misure eseguite sul motore reale con il protocollo di [MEASUREMENTS.md](MEASUREMENTS.md):
`zygote_reverb_render` produce le risposte all'impulso (48 kHz, dry escluso, pre-delay 0, modulazione 0
per le misure di decadimento), `Research/Python/validate_models.py` le misura con l'harness `zr`
(verificato contro decadimenti analitici). Dati grezzi: `Research/Reports/generated/validation.json`
(rigenerabile). Le sezioni 2, 3, 4, 6 e 10 sono rifatte per la v0.6.0 con il motore *Current*; 8 e 9 descrivono la v0.5.0, cioè il motore
*Classic 0.5*. Il costo CPU **non** è stato rimisurato e resta quello della v0.4.0. I valori delle versioni precedenti vengono dallo stesso rapporto nel loro tag o dal
loro binario, misurato con lo stesso metodo.

## 1. Costo CPU (v0.4.0)

> Non rimisurato per la v0.5.0 né per la v0.6.0, della cui rete sono state solo contate le operazioni (circa il 40 % in meno della v0.5 di base,
> [RING_THEORY.md](RING_THEORY.md) §8). La rete della v0.5 usa ritardi di scattering più lunghi con lo stesso numero di operazioni per
> campione; le funzioni nuove, spente, non vengono eseguite; a silenzio il motore non gira affatto. Non sono state fatte
> misure che quantifichino la differenza.

Tempo di CPU del processo di rendering, in percentuale di un core per la durata dell'audio (Ryzen 5 3600,
stereo, blocchi di 512 campioni). I due binari sono stati **alternati** sullo stesso segnale mentre la
macchina era occupata al 60–90 % da altri lavori: i valori assoluti sono pessimistici, il rapporto fra le
due colonne è quello che conta.

| Configurazione (v0.3.0 → v0.4.0) | 44,1 kHz | 48 kHz | 96 kHz | 192 kHz |
|---|---|---|---|---|
| Hall, 16 linee (default) | 4,1 → 2,5 % | 4,6 → 2,6 % | 9,5 → 5,6 % | 20,0 → 11,7 % |
| + due EQ grafici a 31 bande | 7,0 → 3,4 % | 7,9 → 3,5 % | 15,6 → 6,7 % | 31,7 → 14,7 % |
| + tutte le bande parametriche | 6,5 → 3,5 % | 7,2 → 3,7 % | 13,8 → 7,2 % | 26,6 → 15,3 % |
| + decay EQ completo | 9,0 → 3,6 % | 7,9 → 3,0 % | 15,6 → 5,9 % | 30,8 → 12,8 % |
| + tutti i controlli intelligenti | 4,3 → 2,5 % | 5,6 → 3,2 % | 11,1 → 6,6 % | 21,6 → 13,3 % |
| Tutto acceso insieme | 14,2 → 5,6 % | 13,0 → 4,8 % | 28,9 → 11,6 % | 63,1 → 23,8 % |
| Convoluzione, IR stereo di 10 s | 5,8 → 2,2 % | 5,7 → 1,9 % | 15,6 → 4,7 % | 43,8 → 9,5 % |

La rete nuova fa più lavoro della vecchia (interpolatore a 12 punti, scattering, quattro prese per linea,
spesso più linee) e costa comunque il 40 % in meno: a parità di struttura (motore Classic) il risparmio è
di circa il 60 %. Fonti del guadagno: blocchi di 16 campioni nella rete e di 64 nel motore, kernel
SSE2/AVX2, cascata SVF vettoriale, FFT radice 4, segmento lungo della convoluzione, nessun logaritmo nei
rivelatori a riposo, mappatura dei parametri solo quando cambiano.

`setSettings()` (una volta per blocco dell'host): 1,7 µs. Con il decay EQ in movimento la v0.3 ci passava
0,66 ms con 16 linee e 1,3 ms con 32; ora il progetto avanza di una linea ogni ~0,3 ms (circa 10 µs l'una).

## 2. Decadimento a banda piatta, struttura e stereo

Decadimento uguale su tutte le bande (rapporti basse/alte = 1), dimensioni 25/50/75 %, T60 richiesti
0,6/2/5 s. "Linee" è il numero effettivo (dalla v0.6 quello scelto con *Density*). NED ≥ 0,9:
primo istante con densità d'eco normalizzata ≥ 0,9. IACC: massimo della correlazione L/R entro ±1 ms.

| Modello | Dim. | T60 richiesto | Linee | T30 | errore | EDT | C80 | D50 | NED ≥ 0,9 | IACC early | IACC late |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Room | 25 % | 0.6 s | 16 | 0.598 s | -0.3 % | 0.41 s | +10.1 dB | 0.81 | 8 ms | 0.14 | 0.04 |
| Room | 25 % | 2.0 s | 16 | 2.004 s | +0.2 % | 1.89 s | +0.6 dB | 0.44 | 8 ms | 0.12 | 0.02 |
| Room | 25 % | 5.0 s | 16 | 5.001 s | +0.0 % | 4.91 s | -3.7 dB | 0.24 | 8 ms | 0.12 | 0.01 |
| Room | 50 % | 0.6 s | 16 | 0.592 s | -1.3 % | 0.37 s | +10.9 dB | 0.82 | 3 ms | 0.12 | 0.03 |
| Room | 50 % | 2.0 s | 16 | 1.997 s | -0.2 % | 1.88 s | +1.4 dB | 0.47 | 5 ms | 0.10 | 0.02 |
| Room | 50 % | 5.0 s | 16 | 4.996 s | -0.1 % | 4.95 s | -3.5 dB | 0.24 | 5 ms | 0.10 | 0.01 |
| Room | 75 % | 0.6 s | 16 | 0.586 s | -2.4 % | 0.36 s | +11.4 dB | 0.83 | 5 ms | 0.10 | 0.04 |
| Room | 75 % | 2.0 s | 16 | 1.991 s | -0.5 % | 1.81 s | +1.8 dB | 0.49 | 4 ms | 0.08 | 0.02 |
| Room | 75 % | 5.0 s | 16 | 5.003 s | +0.1 % | 4.91 s | -3.1 dB | 0.26 | 4 ms | 0.08 | 0.01 |
| Chamber | 25 % | 0.6 s | 16 | 0.594 s | -1.1 % | 0.42 s | +9.7 dB | 0.79 | 7 ms | 0.12 | 0.03 |
| Chamber | 25 % | 2.0 s | 16 | 1.993 s | -0.4 % | 1.90 s | +0.6 dB | 0.42 | 8 ms | 0.08 | 0.02 |
| Chamber | 25 % | 5.0 s | 16 | 5.001 s | +0.0 % | 5.00 s | -4.4 dB | 0.20 | 8 ms | 0.08 | 0.01 |
| Chamber | 50 % | 0.6 s | 16 | 0.587 s | -2.2 % | 0.39 s | +10.4 dB | 0.79 | 5 ms | 0.09 | 0.03 |
| Chamber | 50 % | 2.0 s | 16 | 1.990 s | -0.5 % | 1.82 s | +1.0 dB | 0.44 | 5 ms | 0.08 | 0.02 |
| Chamber | 50 % | 5.0 s | 16 | 5.008 s | +0.2 % | 4.94 s | -3.8 dB | 0.22 | 5 ms | 0.06 | 0.01 |
| Chamber | 75 % | 0.6 s | 16 | 0.584 s | -2.6 % | 0.41 s | +10.1 dB | 0.75 | 3 ms | 0.08 | 0.05 |
| Chamber | 75 % | 2.0 s | 16 | 1.992 s | -0.4 % | 1.82 s | +1.2 dB | 0.43 | 2 ms | 0.07 | 0.02 |
| Chamber | 75 % | 5.0 s | 16 | 5.000 s | +0.0 % | 4.91 s | -3.8 dB | 0.22 | 2 ms | 0.06 | 0.01 |
| Hall | 25 % | 0.6 s | 16 | 0.588 s | -1.9 % | 0.51 s | +8.8 dB | 0.67 | 3 ms | 0.06 | 0.06 |
| Hall | 25 % | 2.0 s | 16 | 2.001 s | +0.0 % | 1.87 s | +0.6 dB | 0.37 | 3 ms | 0.05 | 0.02 |
| Hall | 25 % | 5.0 s | 16 | 5.004 s | +0.1 % | 4.96 s | -4.3 dB | 0.18 | 3 ms | 0.05 | 0.01 |
| Hall | 50 % | 0.6 s | 16 | 0.569 s | -5.1 % | 0.60 s | +6.9 dB | 0.60 | 3 ms | 0.09 | 0.06 |
| Hall | 50 % | 2.0 s | 16 | 2.002 s | +0.1 % | 1.83 s | +0.3 dB | 0.35 | 3 ms | 0.08 | 0.02 |
| Hall | 50 % | 5.0 s | 16 | 4.998 s | -0.0 % | 4.95 s | -4.3 dB | 0.18 | 3 ms | 0.08 | 0.01 |
| Hall | 75 % | 0.6 s | 16 | 0.535 s | -10.9 % | 0.70 s | +5.7 dB | 0.55 | 3 ms | 0.07 | 0.07 |
| Hall | 75 % | 2.0 s | 16 | 2.006 s | +0.3 % | 1.76 s | +0.1 dB | 0.32 | 3 ms | 0.07 | 0.02 |
| Hall | 75 % | 5.0 s | 16 | 4.997 s | -0.1 % | 4.92 s | -4.3 dB | 0.17 | 3 ms | 0.07 | 0.01 |
| Cathedral | 25 % | 0.6 s | 16 | 0.523 s | -12.8 % | 0.81 s | +5.4 dB | 0.55 | 4 ms | 0.08 | 0.06 |
| Cathedral | 25 % | 2.0 s | 16 | 1.991 s | -0.5 % | 1.81 s | -0.4 dB | 0.32 | 4 ms | 0.08 | 0.02 |
| Cathedral | 25 % | 5.0 s | 16 | 5.011 s | +0.2 % | 4.86 s | -4.7 dB | 0.16 | 4 ms | 0.08 | 0.02 |
| Cathedral | 50 % | 0.6 s | 16 | 0.533 s | -11.2 % | 0.81 s | +5.5 dB | 0.50 | 3 ms | 0.09 | 0.07 |
| Cathedral | 50 % | 2.0 s | 16 | 1.992 s | -0.4 % | 1.84 s | -0.2 dB | 0.30 | 3 ms | 0.10 | 0.02 |
| Cathedral | 50 % | 5.0 s | 16 | 4.995 s | -0.1 % | 4.91 s | -4.5 dB | 0.16 | 3 ms | 0.09 | 0.01 |
| Cathedral | 75 % | 0.6 s | 16 | 0.565 s | -5.9 % | 0.77 s | +4.7 dB | 0.52 | 3 ms | 0.11 | 0.07 |
| Cathedral | 75 % | 2.0 s | 16 | 1.992 s | -0.4 % | 1.91 s | -0.6 dB | 0.31 | 3 ms | 0.11 | 0.02 |
| Cathedral | 75 % | 5.0 s | 16 | 5.004 s | +0.1 % | 4.96 s | -4.8 dB | 0.16 | 3 ms | 0.11 | 0.01 |
| Plate | 25 % | 0.6 s | 16 | 0.599 s | -0.1 % | 0.62 s | +6.7 dB | 0.66 | 5 ms | 0.03 | 0.04 |
| Plate | 25 % | 2.0 s | 16 | 1.995 s | -0.3 % | 2.00 s | -1.7 dB | 0.28 | 5 ms | 0.04 | 0.02 |
| Plate | 25 % | 5.0 s | 16 | 4.999 s | -0.0 % | 5.03 s | -6.5 dB | 0.12 | 5 ms | 0.03 | 0.01 |
| Plate | 50 % | 0.6 s | 16 | 0.599 s | -0.1 % | 0.63 s | +6.5 dB | 0.65 | 5 ms | 0.04 | 0.03 |
| Plate | 50 % | 2.0 s | 16 | 1.999 s | -0.0 % | 2.00 s | -1.8 dB | 0.27 | 4 ms | 0.02 | 0.01 |
| Plate | 50 % | 5.0 s | 16 | 4.994 s | -0.1 % | 5.04 s | -6.5 dB | 0.12 | 4 ms | 0.03 | 0.01 |
| Plate | 75 % | 0.6 s | 16 | 0.597 s | -0.5 % | 0.61 s | +6.9 dB | 0.66 | 5 ms | 0.04 | 0.03 |
| Plate | 75 % | 2.0 s | 16 | 1.996 s | -0.2 % | 2.00 s | -1.8 dB | 0.27 | 8 ms | 0.04 | 0.02 |
| Plate | 75 % | 5.0 s | 16 | 5.008 s | +0.2 % | 5.01 s | -6.4 dB | 0.12 | 5 ms | 0.02 | 0.01 |
| Ambience | 25 % | 0.6 s | 16 | 0.603 s | +0.5 % | 0.43 s | +9.7 dB | 0.80 | 5 ms | 0.14 | 0.03 |
| Ambience | 25 % | 2.0 s | 16 | 1.999 s | -0.1 % | 1.97 s | +0.3 dB | 0.40 | 5 ms | 0.11 | 0.01 |
| Ambience | 25 % | 5.0 s | 16 | 5.000 s | +0.0 % | 4.94 s | -3.1 dB | 0.27 | 4 ms | 0.13 | 0.01 |
| Ambience | 50 % | 0.6 s | 16 | 0.593 s | -1.2 % | 0.39 s | +10.4 dB | 0.82 | 9 ms | 0.11 | 0.04 |
| Ambience | 50 % | 2.0 s | 16 | 2.007 s | +0.4 % | 1.88 s | +1.0 dB | 0.45 | 4 ms | 0.09 | 0.02 |
| Ambience | 50 % | 5.0 s | 16 | 5.002 s | +0.0 % | 4.90 s | -2.5 dB | 0.29 | 4 ms | 0.10 | 0.01 |
| Ambience | 75 % | 0.6 s | 16 | 0.593 s | -1.2 % | 0.37 s | +11.0 dB | 0.82 | 5 ms | 0.12 | 0.03 |
| Ambience | 75 % | 2.0 s | 16 | 2.003 s | +0.1 % | 1.86 s | +1.4 dB | 0.47 | 7 ms | 0.10 | 0.02 |
| Ambience | 75 % | 5.0 s | 16 | 4.997 s | -0.1 % | 4.90 s | -2.5 dB | 0.29 | 5 ms | 0.11 | 0.01 |

## 3. Decadimento dipendente dalla frequenza

T60 medio 2 s, crossover 250 Hz e 4 kHz, T30 misurato per ottava. Obiettivi: Hall 4 s sotto 250 Hz e
1 s sopra 4 kHz; Room 3 s e 0,8 s; Plate 2 s e 1,6 s.

| Modello | Basse ×, alte × | 125 Hz | 250 Hz | 500 Hz | 1000 Hz | 2000 Hz | 4000 Hz | 8000 Hz |
|---|---|---|---|---|---|---|---|---|
| Hall | 2.0×, 0.5× | 3.60 s | 2.74 s | 2.15 s | 1.97 s | 1.78 s | 1.37 s | 1.06 s |
| Room | 1.5×, 0.4× | 2.87 s | 2.42 s | 2.04 s | 1.94 s | 1.69 s | 1.24 s | 0.88 s |
| Plate | 1.0×, 0.8× | 1.99 s | 1.96 s | 1.97 s | 1.98 s | 1.94 s | 1.78 s | 1.64 s |

## 4. Lettura dei risultati

- **Precisione del decadimento**: per T60 di 2 e 5 s il T30 misurato è entro ±0,5 % del valore richiesto in tutti i 36 casi
  (JND ISO 3382: 5 %). Al centro delle bande lontane dai crossover anche il decadimento per banda resta entro circa il 10 %;
  vicino ai crossover la transizione è graduale (shelf monotoni).
- **Attacco della coda (EDT)**: per 2 s richiesti Room 1,81–1,89 s, Chamber 1,82–1,90, Hall 1,76–1,87, Cathedral 1,81–1,91, Plate 2,00, Ambience
  1,86–1,97 (con le riflessioni accese; la coda da sola 1,00 volte il T60).
- **Densità** (NED ≥ 0,9): **2–9 ms in tutti i modelli e a tutte le dimensioni** (v0.5: Room 21–36, Chamber 25–46, Hall 71–123, Cathedral 60–86,
  Plate 5–11, Ambience 18–28).
- **Stereo**: IACC early 0,05–0,14, coda 0,01–0,07 (v0.5: fino a 0,26 e 0,25).
- **Decadimenti brevi in spazi grandi** (0,6 s): combinazione fisicamente incoerente; il T30 di Hall e Cathedral va da 0,52 a 0,59 s e l'EDT sale a
  0,5–0,8 s (v0.5: fino a 1,2) perché le riflessioni, che da sole durano di più, contano molto.
- **Riflessioni forti nelle stanze a T60 breve**: con 0,6 s l'EDT di Room e Chamber scende a 0,36–0,42 s (C80 attorno a +10 dB): plausibile per una
  stanza, da tenere presente.

## 5. Test automatici

**Stato alla release v0.6.0:** 277 voci CTest superate (226 della libreria DSP): libreria, plug-in, e i binari VST3, CLAP e LV2 costruiti, ciascuno in un
host del suo formato. Su questa versione AddressSanitizer non è stato eseguito. Rispetto alla v0.5 si aggiungono:

- **anello** (`RingNetworkTests`): coda più uniforme del rumore in ogni modello, ogni ottava che svanisce regolare anche se smorzata, energia
  proporzionale al decadimento da 0,15 a 8 s, decadimento per banda, con pendenze e con decay EQ, livello contro la v0.5, limite del guadagno, canali
  scorrelati in ogni istante, freeze e *Infinite*, shimmer, ogni regolazione che salta senza click, rete cambiata in corsa identica a una nuova, cambi
  casuali di tutto senza crescita d'energia né allocazioni, kernel identico al bit fra SSE2 e AVX2, passaggio fra anello e rete *Classic*;
- **transizioni** (`SmoothChangeTests`): ogni controllo di ogni nodo che salta resta a −85 dB dal segnale (v0.5: −60), livellamenti e LFO nuovi;
- **compatibilità**: sessioni e preset delle versioni 1–4 con il motore e i valori predefiniti del loro tempo, in entrambi gli slot di A/B;
- **rigonfiamento**: accorciare il decadimento non alza mai la coda sopra quella lasciata a sé, tutti i motori;
- **revisioni** (`Review6Tests`, due casi di `RingNetworkTests`, uno di `ConvolutionNodeTests`): due revisioni indipendenti del codice prima del rilascio
  hanno trovato 19 difetti, una terza altri 5 nelle correzioni; tutti corretti. Per ognuno che si possa provare qui c'è il controllo che l'avrebbe trovato.
  Quelli della libreria DSP sono stati eseguiti anche sul codice di prima, dove falliscono ([DEVELOPMENT_LOG.md](DEVELOPMENT_LOG.md));
- **avvio**: 24 regolazioni casuali di tutto, fatte prima del primo campione, danno gli stessi campioni di un avvio con quelle regolazioni.

**Stato alla release v0.5.0:** 235 voci CTest superate: libreria DSP, plug-in, e i binari VST3, CLAP e LV2 costruiti,
ciascuno in un host del suo formato. I 185 casi della libreria DSP sono eseguiti anche sotto AddressSanitizer, senza errori di
memoria. Rispetto alla v0.4 si aggiungono:

- **identità**: i 281 preset della v0.4.0 resi dal programma di allora e con *Classic 0.4*, campioni confrontati (script di
  sviluppo, 281 su 281);
- **rete**: dispersione spettrale, matrice rotante, correzione tonale, bande in dB/s, Adaptive Decay, cambi di struttura con
  scattering lungo, un solo pre-delay per riflessioni e coda;
- **filtri**: EQ grafico a ±18 dB, high cut a 24 dB/ottava, ogni salto di controllo sotto −60 dB;
- **riflessioni**: figure polari, diffusione delle pareti a energia costante;
- **convoluzione**: aggancio ibrido, rumore di fondo, piastra e stanza contro le loro leggi, accordo all'IR;
- **carattere**: banda, ribaltamento, grana, silenzio finale e clock mobile dei convertitori; gate;
- **delay**: ripetizioni intonate a tempo, passive, senza click, ferme durante il freeze;
- **grafo**: ogni preset di routing senza cicli o garantito stabile con ogni motore;
- **plug-in**: annulla (un'azione, un passo), A/B e morphing, MIDI, matrice di modulazione, riposo sul silenzio, surround,
  blocchi più lunghi di quelli annunciati, tag e ricerca, tutti i 335 preset resi;
- **revisioni** (`ReviewTests`, `PluginReviewTests`): tre revisioni indipendenti del codice prima del rilascio hanno trovato 45
  difetti; per ognuno che si possa provare senza una DAW c'è il controllo che l'avrebbe trovato. Fra questi: nessun rigonfiamento
  della coda quando il decadimento si accorcia (2,5, 10 e 30 → 0,1 s, tutti i motori), stesso suono dopo un cambio di frequenza o un
  `reset()` e con ogni dimensione di blocco, tutti i salti dei controlli dietro a un interruttore.

**Stato alla release v0.4.0:** 157 voci CTest superate — 140 casi Catch2 della libreria DSP, 14 casi
d'integrazione del plug-in, 3 casi di hosting VST3 reale. I casi DSP sono eseguiti anche sotto
AddressSanitizer, senza errori di memoria. Rispetto alla v0.3 si aggiungono:

- **rete**: kernel SSE2/AVX2 identici bit per bit, motore Classic identico alla v0.3, interpolatore, scattering,
  prese, pendenze, modi di freeze, shimmer, progetto a passi; una rete cambiata in funzione finisce identica a una
  nuova; bande di decadimento sovrapposte restano contrattive;
- **cambi senza click**: ogni controllo di ogni nodo saltato sotto un tono; cambi a pochi millisecondi l'uno
  dall'altro; ritorno dal bypass; tagli risintonizzati;
- **filtri**: 60.000 progetti casuali stabili, risonanze confrontate con il prototipo, limite di feedback contro
  una ricerca fitta, stessi campioni per ogni dimensione di blocco;
- **convoluzione**: segmento lungo a 48–192 kHz, molla, morphing, ibrido (EDT e livello), IR conservata dopo una
  nuova `prepareToPlay`, IR pronta al primo blocco in rendering offline;
- **tempo**: delay al contrario, cinque leggi di cambio, stadi del ping-pong che entrano vuoti;
- **memoria**: nodi spenti azzerati a fette e vuoti al ritorno; nulla di vecchio da EQ, shimmer, registratore;
- **analisi e coda**: lunghezza comunicata contro quella resa, registratore, adattamento delle pendenze disegnate;
- **preset e sessioni**: migrazione al motore Classic, tutti i 281 preset resi, file IR salvato per entrambe le
  sorgenti.

**Stato alla release v0.3.0:** 102 voci CTest superate — 90 casi Catch2 della libreria DSP, 9 casi
d'integrazione del plug-in, 3 casi di hosting VST3 reale. Rispetto alla v0.2 si aggiungono: bande SVF
contro i biquad RBJ, EQ parametrico (bypass esatto, crossfade, modi stereo, guadagno massimo), EQ
grafico (accuratezza di tutte le configurazioni 10/15/31 bande a 44,1–192 kHz), decay EQ (progetto per
linea e T30 renderizzato in banda stretta), feedback EQ (limite del feedback dal picco del loop),
controlli intelligenti (trasparenza a zero, ducking durante e dopo l'ingresso, destinazione "late",
chiave sidechain e ripiego, guardia su click e suoni sostenuti, de-esser su sibilanti e voce, tamer dei
medio-bassi, modulation EQ, motore senza allocazioni con tutto attivo), analisi della coda (casi
sintetici, falsi positivi, somma delle energie, frequenze di campionamento), layout dei bus con
sidechain e ducking da sidechain attraverso il processore, analisi di una regolazione renderizzata con
il thread di lavoro, rendering di tutti i **250** preset, hosting VST3 con il bus sidechain attivo.

**Stato alla release v0.2.0:**

79 voci CTest superate: 69 casi Catch2 della libreria DSP (circa 6 milioni di asserzioni) — fondamenta
DSP, FDN (precisione del T60, contrattività, stabilità con parametri casuali, freeze), riflessioni e
diffusione, delay/ping-pong/chorus/flanger, motore e grafo (invarianza al blocco, analisi di stabilità,
Cycle Guard, assenza di allocazioni), modelli d'algoritmo, parametri, e dalla v0.2 convoluzione (piano
delle partizioni, esattezza contro convoluzione diretta, latenza zero, true stereo, cambio di IR, reset,
assenza di allocazioni, IR lunghe e taglio alla capacità), strumenti IR (ricampionamento, elaborazione,
analisi, IR sintetiche) e nodo CONV (bound di guadagno, accordo ibrido, ciclo di vita); 7 casi
d'integrazione del plug-in (parametri, stato, layout e bypass, libreria di preset, rendering di tutti i
201 preset con l'IR costruita, IR incorporata attraverso il processore, file WAV/stato/ricampionamento/
cattura); 3 casi di hosting VST3 reale.

## 6. Convoluzione e modalità ibrida

`Research/Python/validate_convolution.py` con `zygote_reverb_render --ir` (48 kHz).

**Esattezza e latenza.** IR stereo casuale di 1,5 s scritta in WAV e resa dal nodo CONV (impulso
unitario, solo wet) contro l'IR dopo l'elaborazione del plug-in: errore massimo 8,8·10⁻⁹ (−135 dB
rispetto al picco), primo campione d'uscita al campione 0 (latenza zero), uscita dopo l'IR 2,2·10⁻¹¹.
Nei test unitari l'errore contro la convoluzione diretta resta sotto 2·10⁻⁵ con ingressi casuali e IR da
50 a 20 000 tap, e sotto 2·10⁻⁶ con IR di 150 000 tap a 48, 96 e 192 kHz (segmento lungo) e blocchi di
lunghezza casuale; true stereo, cambio di IR e reset sono verificati campione per campione.

**Ibrido contro convoluzione completa** (split 80 ms, IR incorporate naturali; "energia tardiva" =
energia per ottava dopo 100 ms, ibrido meno convoluzione):

| IR | T30 conv / ibrido | EDT conv / ibrido | T30 125 Hz | T30 1 kHz | T30 8 kHz | energia tardiva Δ 125 / 1k / 8k |
|---|---|---|---|---|---|---|
| Velvet Room | 0,69 / 0,69 s | 0,58 / 0,54 s | 0,85 / 0,85 s | 0,83 / 0,82 s | 0,51 / 0,50 s | −0,87 / +0,02 / −0,29 dB |
| Velvet Hall | 2,35 / 2,41 s | 1,74 / 1,66 s | 3,31 / 3,38 s | 2,57 / 2,59 s | 1,45 / 1,41 s | −0,43 / +0,18 / −0,27 dB |
| Velvet Cathedral | 5,49 / 5,59 s | 3,87 / 3,85 s | 6,90 / 6,91 s | 5,97 / 5,96 s | 3,12 / 2,98 s | 0,00 / +0,09 / −0,19 dB |
| Velvet Plate | 1,79 / 1,80 s | 1,76 / 1,62 s | 2,00 / 2,00 s | 2,02 / 2,00 s | 1,70 / 1,72 s | −0,13 / +0,38 / −0,14 dB |
| Dark Velvet Chamber | 1,55 / 1,55 s | 1,00 / 0,92 s | 1,91 / 1,92 s | 1,59 / 1,57 s | 0,66 / 0,66 s | +0,01 / +0,19 / −0,56 dB |

![EDC convoluzione contro ibrido](images/conv_hybrid_edc.png)

Lettura: T30 a banda larga entro il 3 %, T30 d'ottava entro il 5 % (v0.5: 6 %), energia tardiva entro ±0,9 dB (v0.5: ±0,75), EDT entro l'8 %
(v0.5: 9 %). Attorno allo split, da 30 a 450 ms, la differenza di livello su medie di 5 ms ha valore efficace 0,53–0,64 dB nelle cinque IR (v0.5:
0,53–0,71) e su medie di 30 ms resta fra −0,9 e +0,6 dB (v0.5: −1,1 … +0,8).

**CPU (v0.4.0)**: §1 e tabella seguente (solo CONV nel grafo, minimo di tre giri con altri carichi sulla stessa macchina).

| IR | 44,1 kHz | 48 kHz | 96 kHz | 192 kHz |
|---|---|---|---|---|
| stereo 0,5 s | 0,8 % | 0,9 % | 1,8 % | 3,8 % |
| stereo 2 s | 1,1 % | 1,1 % | 2,9 % | 6,2 % |
| stereo 5 s | 1,4 % | 1,6 % | 3,3 % | 6,9 % |
| stereo 10 s | 1,1 % | 1,2 % | 2,7 % | 6,1 % |
| true stereo 10 s | 1,4 % | 1,6 % | 3,3 % | 7,3 % |
| Ibrido (80 ms di un'IR di 5 s + coda) | 2,7 % | 3,0 % | 6,1 % | 12,5 % |

Le partizioni di un'IR di 10 s sono 57–71 a ogni frequenza (nella v0.3: 117 a 48 kHz, 467 a 192 kHz).

**Carico per passo.** Tutto il lavoro è diviso in passi di 64 campioni e nessun passo contiene una FFT
grande intera (CONVOLUTION_ENGINE §3).

## 7. Sistema EQ e controlli intelligenti

### 7.1 Costo CPU

Vedi §1. Gli stadi spenti non costano nulla di misurabile.

### 7.2 Accuratezza

| Grandezza | Risultato | Fonte |
|---|---|---|
| Bande bilineari (motore Classic) contro biquad RBJ | scarto della risposta complessa < 1e−6 per tutti i tipi | `EqTests` |
| Bande matched contro prototipo analogico, 20 Hz–20 kHz, 44,1–192 kHz | bell, shelf, tilt, tagli a 12 dB ≤ 1,2 dB; tagli a 24 dB ≤ 2,2 dB (di solito ≤ 0,5 dB); bilineari: fino a 8 dB (bell) e 27 dB (passa-basso) | `EqTests` |
| EQ grafico, ±12 dB (10/15/31 bande, 44,1–192 kHz) | < 1,0 dB ai centri, < 1,25 dB tra i centri | `EqTests` |
| EQ grafico, ±18 dB | v0.5: ≤ 0,35 dB ai centri, ≤ 0,30 dB tra i centri (v0.4: fino a 2,9 e 2,8 dB) | `EqTests`, [EQ.md](EQ.md) §3 |
| High cut a 24 dB/ottava contro il prototipo, fino a 20 kHz (6700 progetti per frequenza, Q 0,1–12) | v0.5: ≤ 0,96 dB a 44,1 kHz, ≤ 0,37 dB a 48 kHz (v0.4: 1,66 e 0,60) | `EqTests`, [EQ.md](EQ.md) §2 |
| Decay EQ, progetto per linea | entro il 3 % del T60 richiesto ai centri delle bande | `FdnTests` |
| Decay EQ sul suono renderizzato | vedi §8 | `FdnTests`, §8 |
| Feedback EQ | guadagno di picco del loop ≤ 0,98 con qualunque boost; senza boost limite invariato | `TimeEffectsTests` |
| Modulation EQ, flanger a Low Depth 100 % | identico alla v0.2 campione per campione | `SmartTests`, test delle notch del pettine |
| Modulation EQ, chorus | bande dello split che sommano in modulo piatto (Linkwitz-Riley) | `SmartTests` |
| Analisi della coda (casi noti) | vedi [SMART.md](SMART.md) §6.5: 1234,2 Hz e T60 3,88 s su 1234 Hz / 4 s, nessun falso positivo | `TailAnalysisTests` |

### 7.3 Comportamento dei controlli intelligenti

Verificati dai test: trasparenza esatta con quantità a zero; ducking che riduce il wet durante
l'ingresso e lo rilascia dopo il release; con destinazione "late" le prime riflessioni non si abbassano;
chiave sidechain efficace (oltre 12 dB di differenza tra chiave forte e muta, con ingresso mono e
stereo) e ripiego sull'ingresso segnalato quando il sidechain manca; guardia dei transienti attiva sui
click e mai su un seno stabile; de-esser attivo sulle sibilanti (riduzione oltre 5 dB sopra 8 kHz) e
non su un tono vocale dopo il suo attacco; nessuna allocazione con tutti gli stadi attivi.

## 8. Struttura della coda

### 8.1 v0.4.0 contro v0.5.0

Stesso rendering, senza modulazione, motori *Classic 0.4* e *Current*; definizioni al §8.2.

| Modello, dimensione, T60 | Dispersione | Ripetizione | Densità 0,9 | EDT/T60 |
|---|---|---|---|---|
| Room 50 %, 2 s | 7,2 → 6,3 dB | 0,04 → 0,04 | 4 → 4 ms | 0,95 → 0,96 |
| Chamber 50 %, 2 s | 6,4 → 6,2 dB | 0,03 → 0,03 | 7 → 6 ms | 0,95 → 0,96 |
| Hall 50 %, 2 s | 6,7 → 6,2 dB | 0,05 → 0,05 | 17 → 9 ms | 0,91 → 0,87 |
| Hall 75 %, 4 s | 5,9 → 5,9 dB | 0,03 → 0,03 | 9 → 9 ms | 0,98 → 0,98 |
| Cathedral 75 %, 2 s | 6,0 → 6,0 dB | 0,04 → 0,04 | 32 → 32 ms | 1,07 → 1,07 |
| Cathedral 50 %, 5 s | 5,9 → 5,9 dB | 0,04 → 0,04 | 18 → 18 ms | 0,98 → 0,98 |
| Plate 50 %, 2 s | 8,2 → 6,2 dB | 0,05 → 0,04 | 6 → 6 ms | 1,02 → 1,01 |
| Ambience 50 %, 1 s | 10,3 → 6,2 dB | 0,05 → 0,04 | 13 → 7 ms | 0,92 → 0,90 |

Decay EQ sul suono renderizzato, stesso metodo della tabella del §8.2: errore peggiore **4,7 %** (v0.4: 6,2 %).

### 8.2 v0.3.0 contro v0.4.0

**Quanto è metallica la coda senza modulazione** (motore Classic / Current, stesso rendering). *Dispersione*:
deviazione standard dello spettro della coda attorno alla media locale (5,57 dB per rumore gaussiano;
di più quando pochi modi suonano). *Ripetizione*: massimo dell'autocorrelazione fra 2 e 100 ms, tolto il
decadimento. *Densità*: istante in cui la densità d'eco normalizzata della sola coda raggiunge 0,9.

| Modello, dimensione, T60 | Dispersione | Ripetizione | Densità 0,9 | EDT/T60 |
|---|---|---|---|---|
| Room 50 %, 2 s | 13,1 → 7,2 dB | 0,20 → 0,04 | 30 → 4 ms | 1,00 → 0,95 |
| Chamber 50 %, 2 s | 9,0 → 6,4 dB | 0,19 → 0,03 | 44 → 7 ms | 0,98 → 0,95 |
| Hall 50 %, 2 s | 6,8 → 6,7 dB | 0,20 → 0,05 | 64 → 17 ms | 1,13 → 0,91 |
| Hall 75 %, 4 s | 6,6 → 5,9 dB | 0,19 → 0,03 | 121 → 9 ms | 1,08 → 0,98 |
| Cathedral 75 %, 2 s | 6,2 → 6,0 dB | 0,18 → 0,04 | 111 → 32 ms | 1,87 → 1,07 |
| Cathedral 50 %, 5 s | 6,3 → 5,9 dB | 0,18 → 0,04 | 81 → 18 ms | 1,11 → 0,98 |
| Plate 50 %, 2 s | 9,1 → 8,2 dB | 0,10 → 0,05 | 10 → 6 ms | 1,02 → 1,02 |
| Ambience 50 %, 1 s | 18,8 → 10,3 dB | 0,19 → 0,05 | 25 → 13 ms | 0,92 → 0,92 |

**Decay EQ sul suono renderizzato**: Hall, T60 2 s, T60 in terzi d'ottava dal rapporto d'energia di due
finestre, media di sei dimensioni; errore rispetto al valore richiesto, il peggiore fra 125 Hz e 8 kHz.

| Curva richiesta | v0.3.0, mod. 0 | v0.4.0, mod. 0 | v0.3.0, mod. 40 % | v0.4.0, mod. 40 % |
|---|---|---|---|---|
| una banda ×2 (500 Hz) | 4,9 % | 6,2 % (a 250 Hz) | 5,5 % | 3,3 % |
| una banda ×0,5 (2 kHz) | 4,2 % | 3,3 % | 6,3 % | 3,5 % |
| pendenza ×1,5 … ×0,6 | 0,8 % | 0,8 % | 4,1 % | 0,7 % |
| alternata ×1,4 / ×0,7 | 4,3 % | 3,3 % | 11,8 % | 3,9 % |

Alle bande basse la misura stessa ha qualche punto di rumore (pochi modi per terzo d'ottava).

**Non misurato**: ascolto. Nessun test d'ascolto formale è stato fatto; i numeri dicono che la coda è
più densa, meno periodica e più fedele al decadimento richiesto, non quanto piaccia.

## 9. Cambi di parametro a suono in corso

Un tono passa nel nodo mentre **un** controllo salta: ogni parametro da valore predefinito a massimo, da
massimo a minimo, acceso e spento (1087 salti presenti in entrambe le versioni). Tutto ciò che compare molto
sopra il tono è un gradino nel segnale, cioè un click: 1 kHz con lettura sopra 6 kHz e 90 Hz con lettura
sopra 2 kHz (passa-alto di ordine 8), vale il peggiore dei due. Livelli rispetto al picco del segnale.

| Click più forte di | v0.3.0 | v0.4.0 |
|---|---|---|
| −20 dB | 26 salti | 0 |
| −30 dB | 52 | 3 |
| −40 dB | 77 | 12 |

| Controllo (salto peggiore) | v0.3.0 | v0.4.0 |
|---|---|---|
| Chorus Delay / Voices / Spread | −10 / −13 / −14 dB | −48 / −71 / −66 dB |
| Wow / Flutter | −11 / −17 | −65 / −88 |
| Diffuser: Amount, Size, Stages | −10 … −14 | sotto −85 |
| Algorithm / Size / Density | −15 / −20 / −17 | −71 / −73 / −77 |
| Decay / High Decay | −22 / −23 | −56 / −57 |
| Modulation | −16 | −80 |
| Tagli wet e della convoluzione | −14 … −22 | sotto −95 |
| Duck Range | −23 | −92 |

**v0.5.0**: 1129 salti (i controlli sono di più), **nessuno sopra −60 dB**; nella v0.4.0 erano 120 sopra −60 dB, cinque sopra
−30. Le bande EQ, parametriche e grafiche, muovono i coefficienti campione per campione, i ritardi di chorus e flanger sono
livellati al secondo ordine, la rete passa per progetti intermedi quando il decadimento cambia molto.

**Dietro a un interruttore** (bassi mono, gate, convertitori, correzione tonale, bande in dB/s, Adaptive Decay, Motion e pareti
diffondenti accesi): altri 359 salti. Sopra −60 dB restano un gate che si spalanca in 0,5 ms (soglia da 0 a −80 dB: −50), i
convertitori che si accendono (−59,8) e una terza pendenza che diventa 200 volte più breve (−57). Questo giro ha trovato la
correzione tonale: dieci bande insieme a scalini di 16 campioni, −38 dB; ora −65.

Nella v0.4.0 i tre casi rimasti sopra −30 dB erano salti istantanei di 48 dB di una banda EQ. Esclusi i due pre-delay, che
scorrono di proposito con una piega d'intonazione, e i controlli che traspongono il tono (shimmer, Repeat Pitch). La regressione è coperta da `SmoothChangeTests`, che
muove ogni controllo dei nodi.

## 10. La coda e i controlli della v0.6.0

`Research/Python/validate_tail.py`, motore *Current* contro *Classic 0.5* (identico alla v0.5.0) con i valori predefiniti del suo tempo. Metriche in
[MEASUREMENTS.md](MEASUREMENTS.md) §2 e §6.1, teoria in [RING_THEORY.md](RING_THEORY.md).

### 10.1 La coda da sola

Senza riflessioni, decadimento uguale a tutte le frequenze, senza modulazione. Rumore gaussiano: dispersione 5,54 dB, picco 8,2 dB, ripetizione
0,017 (T60 2 s) – 0,024 (1 s).

| Modello, dimensione, T60 | Dispersione | Picco 99,9 % | Ripetizione | Densità 0,9 | EDT/T60 | T30/T60 |
|---|---|---|---|---|---|---|
| Room 25 %, 1 s | 5,81 → 5,20 dB | 9,1 → 7,0 dB | 0,038 → 0,049 | 7 → 4 ms | 1,02 → 1,00 | 0,996 → 0,994 |
| Room 50 %, 2 s | 6,29 → 5,44 dB | 10,7 → 7,8 dB | 0,043 → 0,032 | 4 → 4 ms | 1,01 → 1,01 | 0,997 → 0,998 |
| Chamber 50 %, 2 s | 6,18 → 5,41 dB | 10,3 → 7,6 dB | 0,030 → 0,027 | 9 → 5 ms | 0,99 → 1,01 | 1,004 → 0,994 |
| Hall 50 %, 2 s | 6,24 → 5,25 dB | 10,3 → 7,4 dB | 0,049 → 0,031 | 10 → 5 ms | 1,00 → 1,01 | 1,002 → 0,998 |
| Hall 75 %, 4 s | 6,46 → 5,39 dB | 10,7 → 8,0 dB | 0,025 → 0,026 | 10 → 4 ms | 1,01 → 1,00 | 1,001 → 0,999 |
| Cathedral 50 %, 5 s | 6,34 → 5,51 dB | 10,8 → 8,3 dB | 0,037 → 0,024 | 16 → 9 ms | 1,00 → 1,00 | 1,002 → 1,000 |
| Plate 25 %, 1 s | 5,92 → 5,17 dB | 9,0 → 7,0 dB | 0,037 → 0,060 | 8 → 4 ms | 1,01 → 0,99 | 0,995 → 1,003 |
| Plate 50 %, 2 s | 6,23 → 5,42 dB | 10,1 → 7,6 dB | 0,037 → 0,029 | 7 → 4 ms | 1,00 → 1,00 | 1,001 → 0,999 |
| Ambience 25 %, 0.5 s | 6,11 → 5,43 dB | 9,6 → 7,0 dB | 0,080 → 0,051 | 6 → 4 ms | 1,00 → 0,99 | 1,002 → 1,002 |
| Ambience 50 %, 1 s | 5,79 → 5,24 dB | 9,2 → 7,0 dB | 0,038 → 0,043 | 7 → 8 ms | 1,02 → 1,01 | 0,999 → 1,003 |

### 10.2 Le regolazioni di fabbrica

Quattro modelli con il decadimento accordato a un T30 di 2 s (Hall, Plate) o 1 s (Room, Ambience), tutto il resto come all'apertura del plug-in; media su
cinque decadimenti vicini (±3 %), perché su uno solo la misura oscilla di 0,06 dB. Rumore dello stesso colore: dispersione 5,53, ripetizione 0,04–0,05,
a tono tolto 0,03–0,04. *Senza modulazione:*

| Modello | Dispersione | Picco 99,9 % | Ripetizione | a tono tolto | Densità 0,9 | *Evenness* | Mono | IACC |
|---|---|---|---|---|---|---|---|---|
| Hall | 6,31 → 5,31 dB | 10,3 → 7,4 dB | 0,092 → 0,039 | 0,057 → 0,036 | 94,5 → 3,2 ms | 0,34 → 0,41 dB | −3,00 → −3,10 dB | 0,04 → 0,02 |
| Plate | 6,25 → 5,41 dB | 10,0 → 7,7 dB | 0,063 → 0,034 | 0,053 → 0,026 | 7,2 → 3,8 ms | 0,36 → 0,44 dB | −2,95 → −3,04 dB | 0,04 → 0,02 |
| Room | 6,12 → 5,32 dB | 9,8 → 7,2 dB | 0,135 → 0,063 | 0,060 → 0,042 | 34,0 → 2,6 ms | 0,46 → 0,46 dB | −2,73 → −2,69 dB | 0,04 → 0,03 |
| Ambience | 5,81 → 5,23 dB | 9,4 → 7,3 dB | 0,122 → 0,064 | 0,068 → 0,041 | 24,4 → 7,6 ms | 0,35 → 0,31 dB | −2,80 → −2,79 dB | 0,04 → 0,03 |

*Con la modulazione di fabbrica:*

| Modello | Dispersione | Picco 99,9 % | Ripetizione | a tono tolto | Densità 0,9 | *Evenness* | Mono | IACC |
|---|---|---|---|---|---|---|---|---|
| Hall | 6,11 → 5,39 dB | 9,9 → 8,2 dB | 0,111 → 0,038 | 0,065 → 0,030 | 95,0 → 3,2 ms | 0,41 → 0,40 dB | −2,98 → −3,16 dB | 0,05 → 0,02 |
| Plate | 6,22 → 5,47 dB | 10,1 → 7,7 dB | 0,065 → 0,037 | 0,046 → 0,032 | 7,7 → 4,1 ms | 0,45 → 0,47 dB | −2,89 → −3,02 dB | 0,03 → 0,02 |
| Room | 6,11 → 5,27 dB | 9,9 → 7,2 dB | 0,128 → 0,061 | 0,062 → 0,043 | 34,3 → 2,8 ms | 0,49 → 0,43 dB | −2,75 → −2,75 dB | 0,05 → 0,03 |
| Ambience | 6,04 → 5,27 dB | 9,7 → 7,4 dB | 0,110 → 0,060 | 0,072 → 0,040 | 23,7 → 7,5 ms | 0,28 → 0,38 dB | −2,84 → −2,78 dB | 0,05 → 0,03 |

### 10.3 Ogni ottava svanisce regolare

Deviazione del livello, a passi di 20 ms, dal decadimento della propria ottava; media di Room, Hall e Plate alle regolazioni di fabbrica, senza
riflessioni.

| | 250 | 500 | 1000 | 2000 | 4000 | 8000 Hz |
|---|---|---|---|---|---|---|
| rumore ideale | 1,63 | 1,15 | 0,82 | 0,58 | 0,41 | 0,29 |
| v0.5 | 1,57 | 0,97 | 0,71 | 0,56 | 0,42 | 0,32 |
| v0.6, 8 linee | 1,26 | 1,02 | 0,72 | 0,55 | 0,44 | 0,32 |
| v0.6, 16 linee | 1,35 | 0,88 | 0,65 | 0,57 | 0,43 | 0,31 |
| v0.6, 32 linee | 1,29 | 0,87 | 0,72 | 0,56 | 0,36 | 0,24 |

### 10.4 Decay EQ

Curve e tempi per ottava in [RING_THEORY.md](RING_THEORY.md) §8: entro l'8 % del richiesto nella curva in discesa (v0.5: 8 %, ma 80 % a 16 kHz), pari alla v0.5
nelle altre.

### 10.5 Livello

Energia della coda proporzionale al T60 entro 0,2 dB da 0,15 a 8 s (16 linee). Contro la v0.5, fra 250 Hz e 4 kHz, sei modelli, tre dimensioni, T60 0,5 /
1,5 / 4 s: entro ±0,8 dB, media 0 dB, tranne *Ambience* a 4 s (fino a +2,9). La v0.5 perdeva livello nei decadimenti lunghi dei modelli piccoli (Room e
Plate a 10 s: 4 dB), e accorciandoli la coda si gonfiava. *Freeze*: entro 1 dB nei primi due secondi (v0.5: fino a −3,5 dB con code corte).

**A ogni frequenza di campionamento** (22,05 – 192 kHz, Room, Hall e Plate, sola coda a banda piatta): T30 entro lo 0,5 % del richiesto, dispersione
5,1–5,5 dB, livello entro 0,15 dB.

### 10.6 Controlli che saltano

Lo stesso giro del §9 (1488 salti, compresi quelli dietro a un interruttore), con un tono di 1 kHz e uno di 90 Hz, vale il peggiore:

| Più forti di | v0.5.0 | v0.6.0 |
|---|---|---|
| −60 dB | 3 | 2 (protezione d'uscita a +24 dB) |
| −80 dB | — | 3 (gli stessi e il guadagno d'uscita) |
| −100 dB | — | 10 |

I sette fra −93 e −100 dB: soglia e range del ducking (4), ritardo del chorus (2), *Manual* del flanger. La rete da sola, con ogni
regolazione che salta compresi numero di linee, dimensione, semi e passaggio a *Classic 0.5*, resta a −128 dB, il fondo della misura.

### 10.7 Nessuna regressione

- *Classic 0.5*: 335 preset della v0.5.0 e 160 regolazioni casuali resi col programma di allora e con quello attuale: 494 su 495 identici campione per
  campione. L'altro usa *Bass Mono*, corretto in tutti i motori.
- *Classic 0.4*: 281 preset della v0.4.0, 277 identici; gli altri quattro sono ibridi e differiscono solo mentre la coda entra dopo il caricamento
  dell'IR (curva della dissolvenza).
