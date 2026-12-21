# ZYGOTE REVERB — Rapporto di validazione (v0.4.0)

Misure eseguite sul motore reale con il protocollo di [MEASUREMENTS.md](MEASUREMENTS.md):
`zygote_reverb_render` produce le risposte all'impulso (48 kHz, dry escluso, pre-delay 0, modulazione 0
per le misure di decadimento), `Research/Python/validate_models.py` le misura con l'harness `zr`
(verificato contro decadimenti analitici). Dati grezzi: `Research/Reports/generated/validation.json`
(rigenerabile). Nessun confronto con prodotti commerciali è incluso: non ne sono stati misurati. Tutte le
sezioni sono rifatte per la v0.4.0 con il motore *Current*; i valori della v0.3.0 citati vengono dallo
stesso rapporto nel tag `v0.3.0` o dal suo binario, misurato con lo stesso metodo.

## 1. Costo CPU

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
0,6/2/5 s. "Linee" è il numero effettivo (la regola di Schroeder lo alza a 32 quando serve). NED ≥ 0,9:
primo istante con densità d'eco normalizzata ≥ 0,9. IACC: massimo della correlazione L/R entro ±1 ms.

| Modello | Dim. | T60 richiesto | Linee | T30 | errore | EDT | C80 | D50 | NED ≥ 0,9 | IACC early | IACC late |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Room | 25 % | 0.6 s | 16 | 0.601 s | +0.1 % | 0.41 s | +11.3 dB | 0.86 | 25 ms | 0.21 | 0.04 |
| Room | 25 % | 2.0 s | 32 | 2.003 s | +0.1 % | 1.92 s | +1.6 dB | 0.50 | 22 ms | 0.14 | 0.05 |
| Room | 25 % | 5.0 s | 32 | 5.007 s | +0.1 % | 4.96 s | -2.5 dB | 0.30 | 20 ms | 0.18 | 0.04 |
| Room | 50 % | 0.6 s | 16 | 0.592 s | -1.3 % | 0.34 s | +12.1 dB | 0.88 | 34 ms | 0.23 | 0.05 |
| Room | 50 % | 2.0 s | 32 | 2.005 s | +0.2 % | 1.90 s | +2.4 dB | 0.55 | 25 ms | 0.21 | 0.05 |
| Room | 50 % | 5.0 s | 32 | 5.004 s | +0.1 % | 4.97 s | -2.5 dB | 0.31 | 26 ms | 0.20 | 0.05 |
| Room | 75 % | 0.6 s | 16 | 0.596 s | -0.7 % | 0.30 s | +12.4 dB | 0.89 | 30 ms | 0.22 | 0.05 |
| Room | 75 % | 2.0 s | 32 | 2.005 s | +0.3 % | 1.84 s | +2.7 dB | 0.57 | 37 ms | 0.19 | 0.03 |
| Room | 75 % | 5.0 s | 32 | 5.007 s | +0.1 % | 4.98 s | -2.4 dB | 0.31 | 37 ms | 0.18 | 0.02 |
| Chamber | 25 % | 0.6 s | 16 | 0.602 s | +0.4 % | 0.37 s | +11.4 dB | 0.87 | 27 ms | 0.16 | 0.04 |
| Chamber | 25 % | 2.0 s | 32 | 2.001 s | +0.0 % | 1.93 s | +1.8 dB | 0.50 | 33 ms | 0.15 | 0.02 |
| Chamber | 25 % | 5.0 s | 32 | 5.000 s | +0.0 % | 4.98 s | -3.2 dB | 0.26 | 34 ms | 0.14 | 0.02 |
| Chamber | 50 % | 0.6 s | 16 | 0.595 s | -0.9 % | 0.38 s | +10.8 dB | 0.85 | 37 ms | 0.18 | 0.04 |
| Chamber | 50 % | 2.0 s | 32 | 2.005 s | +0.3 % | 1.89 s | +1.4 dB | 0.48 | 30 ms | 0.17 | 0.04 |
| Chamber | 50 % | 5.0 s | 32 | 4.998 s | -0.0 % | 4.97 s | -3.6 dB | 0.25 | 30 ms | 0.16 | 0.03 |
| Chamber | 75 % | 0.6 s | 16 | 0.583 s | -2.9 % | 0.35 s | +11.6 dB | 0.85 | 45 ms | 0.23 | 0.05 |
| Chamber | 75 % | 2.0 s | 16 | 2.008 s | +0.4 % | 1.73 s | +2.6 dB | 0.55 | 42 ms | 0.20 | 0.03 |
| Chamber | 75 % | 5.0 s | 32 | 4.993 s | -0.1 % | 4.93 s | -2.2 dB | 0.32 | 43 ms | 0.20 | 0.02 |
| Hall | 25 % | 0.6 s | 16 | 0.586 s | -2.3 % | 0.52 s | +9.5 dB | 0.72 | 76 ms | 0.15 | 0.06 |
| Hall | 25 % | 2.0 s | 16 | 2.011 s | +0.5 % | 1.84 s | +1.4 dB | 0.44 | 73 ms | 0.14 | 0.02 |
| Hall | 25 % | 5.0 s | 32 | 5.001 s | +0.0 % | 4.91 s | -3.4 dB | 0.23 | 72 ms | 0.10 | 0.05 |
| Hall | 50 % | 0.6 s | 16 | 0.579 s | -3.6 % | 0.66 s | +8.0 dB | 0.63 | 100 ms | 0.14 | 0.11 |
| Hall | 50 % | 2.0 s | 16 | 2.003 s | +0.1 % | 1.81 s | +1.5 dB | 0.41 | 96 ms | 0.13 | 0.03 |
| Hall | 50 % | 5.0 s | 32 | 4.989 s | -0.2 % | 4.93 s | -3.1 dB | 0.23 | 97 ms | 0.14 | 0.03 |
| Hall | 75 % | 0.6 s | 16 | 0.568 s | -5.3 % | 0.83 s | +4.8 dB | 0.49 | 73 ms | 0.12 | 0.06 |
| Hall | 75 % | 2.0 s | 16 | 2.005 s | +0.3 % | 1.87 s | -0.7 dB | 0.28 | 72 ms | 0.11 | 0.02 |
| Hall | 75 % | 5.0 s | 32 | 5.005 s | +0.1 % | 4.96 s | -4.8 dB | 0.15 | 71 ms | 0.10 | 0.04 |
| Cathedral | 25 % | 0.6 s | 16 | 0.529 s | -11.8 % | 1.07 s | +4.8 dB | 0.60 | 60 ms | 0.15 | 0.23 |
| Cathedral | 25 % | 2.0 s | 16 | 2.006 s | +0.3 % | 1.75 s | +0.4 dB | 0.40 | 60 ms | 0.15 | 0.09 |
| Cathedral | 25 % | 5.0 s | 32 | 5.002 s | +0.0 % | 4.83 s | -3.5 dB | 0.23 | 63 ms | 0.14 | 0.04 |
| Cathedral | 50 % | 0.6 s | 16 | 0.555 s | -7.4 % | 1.01 s | +5.1 dB | 0.51 | 72 ms | 0.14 | 0.25 |
| Cathedral | 50 % | 2.0 s | 16 | 2.008 s | +0.4 % | 1.87 s | +0.4 dB | 0.34 | 72 ms | 0.14 | 0.08 |
| Cathedral | 50 % | 5.0 s | 32 | 4.999 s | -0.0 % | 4.89 s | -3.5 dB | 0.20 | 76 ms | 0.14 | 0.03 |
| Cathedral | 75 % | 0.6 s | 16 | 0.594 s | -1.0 % | 1.16 s | +4.6 dB | 0.56 | 85 ms | 0.12 | 0.11 |
| Cathedral | 75 % | 2.0 s | 16 | 2.002 s | +0.1 % | 2.15 s | -0.6 dB | 0.35 | 85 ms | 0.11 | 0.03 |
| Cathedral | 75 % | 5.0 s | 16 | 5.012 s | +0.2 % | 5.05 s | -4.6 dB | 0.19 | 86 ms | 0.11 | 0.02 |
| Plate | 25 % | 0.6 s | 16 | 0.595 s | -0.8 % | 0.62 s | +6.5 dB | 0.63 | 9 ms | 0.07 | 0.06 |
| Plate | 25 % | 2.0 s | 32 | 2.007 s | +0.3 % | 2.00 s | -1.6 dB | 0.27 | 7 ms | 0.06 | 0.03 |
| Plate | 25 % | 5.0 s | 32 | 5.001 s | +0.0 % | 5.05 s | -6.1 dB | 0.13 | 4 ms | 0.05 | 0.02 |
| Plate | 50 % | 0.6 s | 16 | 0.599 s | -0.2 % | 0.61 s | +6.6 dB | 0.65 | 6 ms | 0.08 | 0.04 |
| Plate | 50 % | 2.0 s | 32 | 1.998 s | -0.1 % | 2.04 s | -1.6 dB | 0.27 | 6 ms | 0.05 | 0.03 |
| Plate | 50 % | 5.0 s | 32 | 5.005 s | +0.1 % | 5.00 s | -6.3 dB | 0.12 | 11 ms | 0.06 | 0.04 |
| Plate | 75 % | 0.6 s | 16 | 0.604 s | +0.7 % | 0.62 s | +6.2 dB | 0.61 | 5 ms | 0.07 | 0.05 |
| Plate | 75 % | 2.0 s | 32 | 2.005 s | +0.3 % | 2.00 s | -1.7 dB | 0.26 | 7 ms | 0.05 | 0.03 |
| Plate | 75 % | 5.0 s | 32 | 5.003 s | +0.1 % | 5.03 s | -6.3 dB | 0.11 | 8 ms | 0.06 | 0.03 |
| Ambience | 25 % | 0.6 s | 32 | 0.605 s | +0.8 % | 0.52 s | +9.6 dB | 0.81 | 16 ms | 0.17 | 0.04 |
| Ambience | 25 % | 2.0 s | 32 | 2.000 s | +0.0 % | 2.00 s | +0.3 dB | 0.41 | 16 ms | 0.13 | 0.03 |
| Ambience | 25 % | 5.0 s | 32 | 5.002 s | +0.0 % | 4.98 s | -3.0 dB | 0.27 | 19 ms | 0.18 | 0.04 |
| Ambience | 50 % | 0.6 s | 16 | 0.603 s | +0.5 % | 0.44 s | +10.8 dB | 0.85 | 24 ms | 0.15 | 0.06 |
| Ambience | 50 % | 2.0 s | 32 | 2.001 s | +0.0 % | 1.98 s | +0.9 dB | 0.45 | 20 ms | 0.13 | 0.03 |
| Ambience | 50 % | 5.0 s | 32 | 5.005 s | +0.1 % | 4.97 s | -2.4 dB | 0.31 | 32 ms | 0.15 | 0.04 |
| Ambience | 75 % | 0.6 s | 16 | 0.603 s | +0.4 % | 0.40 s | +11.2 dB | 0.86 | 28 ms | 0.18 | 0.05 |
| Ambience | 75 % | 2.0 s | 32 | 2.004 s | +0.2 % | 1.90 s | +1.7 dB | 0.50 | 25 ms | 0.14 | 0.04 |
| Ambience | 75 % | 5.0 s | 32 | 5.000 s | -0.0 % | 4.95 s | -2.2 dB | 0.32 | 28 ms | 0.18 | 0.04 |

## 3. Decadimento dipendente dalla frequenza

T60 medio 2 s, crossover 250 Hz e 4 kHz, T30 misurato per ottava. Obiettivi: Hall 4 s sotto 250 Hz e
1 s sopra 4 kHz; Room 3 s e 0,8 s; Plate 2 s e 1,6 s.

| Modello | Basse ×, alte × | 125 Hz | 250 Hz | 500 Hz | 1000 Hz | 2000 Hz | 4000 Hz | 8000 Hz |
|---|---|---|---|---|---|---|---|---|
| Hall | 2.0×, 0.5× | 3.70 s | 2.79 s | 2.06 s | 2.00 s | 1.85 s | 1.41 s | 1.04 s |
| Room | 1.5×, 0.4× | 2.89 s | 2.48 s | 2.05 s | 2.00 s | 1.83 s | 1.28 s | 0.86 s |
| Plate | 1.0×, 0.8× | 2.01 s | 2.01 s | 2.02 s | 2.01 s | 1.95 s | 1.79 s | 1.62 s |

## 4. Lettura dei risultati

- **Precisione del decadimento**: per T60 di 2 e 5 s il T30 misurato è entro ±0,5 % del valore richiesto
  in tutti i 36 casi (JND ISO 3382: 5 %). Al centro delle bande lontane dai crossover anche il decadimento
  per banda resta entro circa l'8 %; vicino ai crossover la transizione è graduale (shelf monotoni).
- **Attacco della coda (EDT)**: nella v0.3 l'EDT delle sale grandi superava molto il T60 (Hall 2,13–2,44 s
  e Cathedral 2,55–3,73 s per 2 s richiesti). Ora: **Hall 1,81–1,87 s, Cathedral 1,75–2,15 s**. Le prese
  multiple fanno uscire l'energia a regime da subito e la coda può iniziare prima.
- **Decadimenti brevi in spazi grandi** (0,6 s): il T30 di Hall e Cathedral va da 0,53 a 0,59 s (v0.3:
  0,64–1,00 s). È una combinazione fisicamente incoerente, ma non allunga più il decadimento.
- **Densità** (NED ≥ 0,9): Room 20–37 ms (v0.3: 35–56), Chamber 27–45 (51–79), Hall 71–100 (91–177),
  Cathedral 60–86 (177–288), Plate 4–11 (7–21), Ambience 16–32 (24–59).
- **Stereo**: le riflessioni iniziali non sono più quasi uguali nei due canali: IACC early 0,10–0,15 in
  Hall e Cathedral (v0.3: 0,58–0,83), 0,13–0,23 altrove. La coda resta scorrelata (0,02–0,11; fino a 0,25
  solo per Cathedral a 0,6 s, dove resta poca coda).
- **Riflessioni forti nelle stanze a T60 breve**: con 0,6 s l'EDT di Room e Chamber scende a 0,30–0,41 s
  perché dominano le riflessioni (C80 oltre +11 dB): plausibile per una stanza, da tenere presente.

## 5. Test automatici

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
| Velvet Room | 0,69 / 0,70 s | 0,58 / 0,58 s | 0,85 / 0,90 s | 0,83 / 0,84 s | 0,51 / 0,50 s | −0,89 / +0,79 / +0,21 dB |
| Velvet Hall | 2,35 / 2,38 s | 1,74 / 1,74 s | 3,31 / 3,23 s | 2,57 / 2,56 s | 1,45 / 1,40 s | −0,07 / +0,12 / −0,23 dB |
| Velvet Cathedral | 5,49 / 5,67 s | 3,87 / 3,93 s | 6,90 / 6,90 s | 5,97 / 5,97 s | 3,12 / 3,00 s | 0,00 / +0,30 / −0,16 dB |
| Velvet Plate | 1,79 / 1,78 s | 1,76 / 1,67 s | 2,00 / 1,97 s | 2,02 / 1,99 s | 1,70 / 1,68 s | −0,17 / −0,25 / −0,04 dB |
| Dark Velvet Chamber | 1,55 / 1,57 s | 1,00 / 0,93 s | 1,91 / 1,86 s | 1,59 / 1,57 s | 0,66 / 0,62 s | +0,66 / −0,23 / −0,92 dB |

![EDC convoluzione contro ibrido](images/conv_hybrid_edc.png)

Lettura: T30 a banda larga entro il 3 %, T30 d'ottava entro il 6 %, energia tardiva entro ±0,9 dB. **EDT
entro il 7 %** (v0.3: 4–20 % più corto). Con split a 200 ms l'EDT è entro il 6 % per quattro IR e −10 % per
Velvet Plate (v0.3: fino a −19 %); C80 entro 0,5 dB (v0.3: fino a +2 dB). Resta un calo locale di 1–3 dB
nei 10 ms in cui la coda comincia.

**CPU**: §1 e tabella seguente (solo CONV nel grafo, minimo di tre giri con altri carichi sulla stessa macchina).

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
| EQ grafico, ±18 dB | 1,1–1,3 dB ai centri, 2,7–3,3 dB tra i centri (limite strutturale) | misura di progetto, [EQ.md](EQ.md) §3 |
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

## 8. Struttura della coda: v0.3.0 contro v0.4.0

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

**Non misurato**: ascolto. Nessun test d'ascolto formale è stato fatto; i numeri sopra dicono che la coda è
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

I tre casi rimasti sopra −30 dB sono salti istantanei di 48 dB di una banda EQ. I due pre-delay sono esclusi:
scorrono di proposito, con una piega d'intonazione. La regressione è coperta da `SmoothChangeTests`, che
muove ogni controllo dei nodi.
