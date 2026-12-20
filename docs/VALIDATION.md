# ZYGOTE REVERB — Rapporto di validazione (v0.1.0)

Misure eseguite sul motore reale con il protocollo di [MEASUREMENTS.md](MEASUREMENTS.md):
`zygote_reverb_render` produce le risposte all'impulso (48 kHz, dry escluso, pre-delay 0, modulazione 0
per le misure di decadimento), `Research/Python/validate_models.py` le misura con l'harness `zr`
(verificato contro decadimenti analitici). Dati grezzi: `Research/Reports/generated/validation.json`
(rigenerabile). Nessun confronto con prodotti commerciali è incluso: non ne sono stati misurati.

## 1. Costo CPU

`zygote_reverb_perf`, percentuale del tempo reale di un core (stereo, blocchi di 512 campioni, miglior
tempo su 3 esecuzioni da 20 s), build Release MSVC, macchina di sviluppo:

| Configurazione | 44,1 kHz | 48 kHz | 96 kHz | 192 kHz |
|---|---|---|---|---|
| Hall, 16 linee (default) | 3,19 % | 3,54 % | 7,22 % | 14,50 % |
| Cathedral, 32 linee, 8 s | 5,28 % | 5,56 % | 11,65 % | 23,79 % |
| Plate (32 linee per la regola di Schroeder a 2,5 s) | 5,07 % | 5,92 % | 17,21 % | 25,14 % |
| Tutti i sette nodi attivi (routing Experimental, chorus 8 voci) | 4,42 % | 4,97 % | 9,89 % | 22,52 % |

Una prima misura (stesse configurazioni) dava 5,35 % / 8,27 % / 9,09 % / 7,72 % a 44,1 kHz: le
funzioni trigonometriche degli LFO calcolate a ogni campione (una per linea dell'FDN, due per voce del
chorus) dominavano. Gli LFO ora sono valutati ogni 32 campioni e interpolati linearmente
(`ControlRateLfo`), e il ciclo di smoothing delle mandate viene saltato quando tutte le mandate sono
ferme: −40 % circa, test invariati. Ulteriori ottimizzazioni (SIMD sulle linee) sono in roadmap.

## 2. Decadimento a banda piatta, struttura e stereo

Decadimento uguale su tutte le bande (rapporti basse/alte = 1), dimensioni 25/50/75 %, T60 richiesti
0,6/2/5 s. "Linee" è il numero effettivo (la regola di Schroeder lo alza a 32 quando serve). NED ≥ 0,9:
primo istante con densità d'eco normalizzata ≥ 0,9. IACC: massimo della correlazione L/R entro ±1 ms.

| Modello | Dim. | T60 richiesto | Linee | T30 | errore | EDT | C80 | D50 | NED ≥ 0,9 | IACC early | IACC late |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Room | 25 % | 0.6 s | 16 | 0.608 s | +1.4 % | 0.52 s | +10.4 dB | 0.83 | 42 ms | 0.50 | 0.07 |
| Room | 25 % | 2.0 s | 32 | 1.999 s | -0.0 % | 1.87 s | +3.6 dB | 0.62 | 35 ms | 0.53 | 0.05 |
| Room | 25 % | 5.0 s | 32 | 4.995 s | -0.1 % | 4.92 s | -0.6 dB | 0.42 | 41 ms | 0.57 | 0.03 |
| Room | 50 % | 0.6 s | 16 | 0.608 s | +1.4 % | 0.52 s | +10.0 dB | 0.82 | 56 ms | 0.45 | 0.06 |
| Room | 50 % | 2.0 s | 16 | 1.995 s | -0.2 % | 2.00 s | +1.2 dB | 0.47 | 55 ms | 0.38 | 0.04 |
| Room | 50 % | 5.0 s | 32 | 5.020 s | +0.4 % | 4.90 s | -1.2 dB | 0.38 | 44 ms | 0.48 | 0.03 |
| Room | 75 % | 0.6 s | 16 | 0.596 s | -0.7 % | 0.40 s | +11.3 dB | 0.87 | 41 ms | 0.53 | 0.07 |
| Room | 75 % | 2.0 s | 16 | 2.003 s | +0.1 % | 1.85 s | +2.6 dB | 0.57 | 39 ms | 0.47 | 0.05 |
| Room | 75 % | 5.0 s | 32 | 5.009 s | +0.2 % | 4.83 s | +0.2 dB | 0.47 | 46 ms | 0.53 | 0.04 |
| Chamber | 25 % | 0.6 s | 16 | 0.606 s | +1.0 % | 0.64 s | +8.0 dB | 0.74 | 54 ms | 0.42 | 0.05 |
| Chamber | 25 % | 2.0 s | 16 | 1.993 s | -0.3 % | 2.03 s | -0.2 dB | 0.38 | 53 ms | 0.35 | 0.04 |
| Chamber | 25 % | 5.0 s | 32 | 5.009 s | +0.2 % | 5.01 s | -2.9 dB | 0.28 | 51 ms | 0.43 | 0.03 |
| Chamber | 50 % | 0.6 s | 16 | 0.613 s | +2.2 % | 0.43 s | +10.6 dB | 0.85 | 70 ms | 0.60 | 0.05 |
| Chamber | 50 % | 2.0 s | 16 | 2.002 s | +0.1 % | 1.92 s | +2.4 dB | 0.56 | 71 ms | 0.56 | 0.03 |
| Chamber | 50 % | 5.0 s | 32 | 5.000 s | -0.0 % | 4.88 s | +0.1 dB | 0.47 | 56 ms | 0.60 | 0.02 |
| Chamber | 75 % | 0.6 s | 16 | 0.616 s | +2.6 % | 0.45 s | +9.8 dB | 0.83 | 78 ms | 0.52 | 0.03 |
| Chamber | 75 % | 2.0 s | 16 | 1.994 s | -0.3 % | 1.91 s | +2.0 dB | 0.54 | 79 ms | 0.50 | 0.02 |
| Chamber | 75 % | 5.0 s | 32 | 5.005 s | +0.1 % | 4.81 s | -0.1 dB | 0.46 | 74 ms | 0.53 | 0.03 |
| Hall | 25 % | 0.6 s | 16 | 0.639 s | +6.4 % | 0.75 s | +7.1 dB | 0.71 | 94 ms | 0.59 | 0.04 |
| Hall | 25 % | 2.0 s | 16 | 1.997 s | -0.1 % | 2.13 s | +0.5 dB | 0.45 | 92 ms | 0.58 | 0.03 |
| Hall | 25 % | 5.0 s | 16 | 4.994 s | -0.1 % | 5.04 s | -3.9 dB | 0.25 | 91 ms | 0.58 | 0.02 |
| Hall | 50 % | 0.6 s | 16 | 0.658 s | +9.6 % | 0.83 s | +6.5 dB | 0.67 | 128 ms | 0.65 | 0.05 |
| Hall | 50 % | 2.0 s | 16 | 2.000 s | -0.0 % | 2.23 s | +0.5 dB | 0.43 | 130 ms | 0.65 | 0.02 |
| Hall | 50 % | 5.0 s | 16 | 5.008 s | +0.2 % | 5.09 s | -3.7 dB | 0.24 | 131 ms | 0.65 | 0.01 |
| Hall | 75 % | 0.6 s | 16 | 0.682 s | +13.7 % | 1.04 s | +4.8 dB | 0.56 | 177 ms | 0.75 | 0.09 |
| Hall | 75 % | 2.0 s | 16 | 1.996 s | -0.2 % | 2.44 s | -0.5 dB | 0.35 | 174 ms | 0.75 | 0.03 |
| Hall | 75 % | 5.0 s | 16 | 5.000 s | -0.0 % | 5.21 s | -4.6 dB | 0.19 | 173 ms | 0.75 | 0.02 |
| Cathedral | 25 % | 0.6 s | 16 | 0.698 s | +16.3 % | 1.48 s | +4.4 dB | 0.65 | 177 ms | 0.81 | 0.32 |
| Cathedral | 25 % | 2.0 s | 16 | 2.002 s | +0.1 % | 2.55 s | -0.1 dB | 0.44 | 177 ms | 0.81 | 0.10 |
| Cathedral | 25 % | 5.0 s | 16 | 4.997 s | -0.1 % | 5.25 s | -4.0 dB | 0.25 | 179 ms | 0.81 | 0.04 |
| Cathedral | 50 % | 0.6 s | 16 | 0.784 s | +30.6 % | 1.56 s | +6.9 dB | 0.65 | 186 ms | 0.82 | 0.49 |
| Cathedral | 50 % | 2.0 s | 16 | 2.017 s | +0.9 % | 2.93 s | +2.2 dB | 0.49 | 203 ms | 0.82 | 0.13 |
| Cathedral | 50 % | 5.0 s | 16 | 5.001 s | +0.0 % | 5.41 s | -1.9 dB | 0.31 | 203 ms | 0.82 | 0.05 |
| Cathedral | 75 % | 0.6 s | 16 | 1.003 s | +67.1 % | 1.31 s | +9.4 dB | 0.71 | 263 ms | 0.83 | 0.20 |
| Cathedral | 75 % | 2.0 s | 16 | 2.004 s | +0.2 % | 3.73 s | +2.3 dB | 0.50 | 288 ms | 0.83 | 0.03 |
| Cathedral | 75 % | 5.0 s | 16 | 5.003 s | +0.1 % | 5.77 s | -2.3 dB | 0.29 | 285 ms | 0.83 | 0.01 |
| Plate | 25 % | 0.6 s | 16 | 0.600 s | +0.1 % | 0.64 s | +5.3 dB | 0.55 | 8 ms | 0.05 | 0.07 |
| Plate | 25 % | 2.0 s | 32 | 2.009 s | +0.4 % | 2.02 s | -2.5 dB | 0.21 | 9 ms | 0.05 | 0.03 |
| Plate | 25 % | 5.0 s | 32 | 5.001 s | +0.0 % | 5.01 s | -7.3 dB | 0.08 | 7 ms | 0.06 | 0.03 |
| Plate | 50 % | 0.6 s | 16 | 0.601 s | +0.1 % | 0.67 s | +4.7 dB | 0.48 | 10 ms | 0.05 | 0.05 |
| Plate | 50 % | 2.0 s | 32 | 2.003 s | +0.2 % | 2.02 s | -2.8 dB | 0.20 | 12 ms | 0.06 | 0.04 |
| Plate | 50 % | 5.0 s | 32 | 5.002 s | +0.0 % | 5.02 s | -7.4 dB | 0.08 | 7 ms | 0.04 | 0.03 |
| Plate | 75 % | 0.6 s | 16 | 0.601 s | +0.2 % | 0.69 s | +3.9 dB | 0.44 | 12 ms | 0.05 | 0.04 |
| Plate | 75 % | 2.0 s | 16 | 2.005 s | +0.2 % | 2.03 s | -3.3 dB | 0.17 | 12 ms | 0.05 | 0.04 |
| Plate | 75 % | 5.0 s | 32 | 5.008 s | +0.2 % | 5.04 s | -7.7 dB | 0.07 | 21 ms | 0.05 | 0.02 |
| Ambience | 25 % | 0.6 s | 16 | 0.603 s | +0.4 % | 0.54 s | +9.4 dB | 0.79 | 30 ms | 0.36 | 0.06 |
| Ambience | 25 % | 2.0 s | 32 | 2.002 s | +0.1 % | 1.91 s | +2.0 dB | 0.52 | 24 ms | 0.39 | 0.08 |
| Ambience | 25 % | 5.0 s | 32 | 5.007 s | +0.1 % | 4.90 s | -0.5 dB | 0.43 | 59 ms | 0.50 | 0.04 |
| Ambience | 50 % | 0.6 s | 16 | 0.601 s | +0.1 % | 0.46 s | +10.7 dB | 0.84 | 43 ms | 0.44 | 0.08 |
| Ambience | 50 % | 2.0 s | 32 | 2.001 s | +0.0 % | 1.87 s | +3.4 dB | 0.61 | 27 ms | 0.44 | 0.07 |
| Ambience | 50 % | 5.0 s | 32 | 5.005 s | +0.1 % | 4.88 s | +0.8 dB | 0.50 | 51 ms | 0.51 | 0.04 |
| Ambience | 75 % | 0.6 s | 16 | 0.599 s | -0.1 % | 0.41 s | +11.2 dB | 0.86 | 43 ms | 0.49 | 0.08 |
| Ambience | 75 % | 2.0 s | 32 | 2.001 s | +0.1 % | 1.78 s | +4.1 dB | 0.66 | 40 ms | 0.52 | 0.06 |
| Ambience | 75 % | 5.0 s | 32 | 5.009 s | +0.2 % | 4.85 s | +0.8 dB | 0.50 | 48 ms | 0.55 | 0.04 |

## 3. Decadimento dipendente dalla frequenza

T60 medio 2 s, crossover 250 Hz e 4 kHz, T30 misurato per ottava. Obiettivi: Hall 4 s sotto 250 Hz e
1 s sopra 4 kHz; Room 3 s e 0,8 s; Plate 2 s e 1,6 s.

| Modello | Basse ×, alte × | 125 Hz | 250 Hz | 500 Hz | 1000 Hz | 2000 Hz | 4000 Hz | 8000 Hz |
|---|---|---|---|---|---|---|---|---|
| Hall | 2.0×, 0.5× | 3.80 s | 2.72 s | 2.12 s | 2.01 s | 1.87 s | 1.41 s | 1.05 s |
| Room | 1.5×, 0.4× | 2.89 s | 2.50 s | 2.05 s | 1.97 s | 1.82 s | 1.30 s | 0.84 s |
| Plate | 1.0×, 0.8× | 2.07 s | 2.00 s | 2.01 s | 1.99 s | 1.95 s | 1.78 s | 1.63 s |

## 4. Lettura dei risultati

- **Precisione del decadimento**: per T60 di 2 e 5 s il T30 misurato è entro ±1 % del valore richiesto
  in tutti i 36 casi (JND ISO 3382: 5 %). Al centro delle bande lontane dai crossover anche il
  decadimento per banda resta entro circa il 5 % (Hall 125 Hz −5 %, 8 kHz +5 %; Room 125 Hz −3,7 %,
  8 kHz +5 %; Plate 8 kHz +1,9 %); vicino ai crossover la transizione è graduale (shelf monotoni).
- **Decadimenti brevi in spazi grandi**: con T60 0,6 s, Hall e Cathedral misurano T30 più lunghi
  (fino a 1,0 s per Cathedral al 75 %): le riflessioni iniziali di una stanza grande (finestra fino a
  150 ms) dominano i primi 35 dB della curva d'energia. È una combinazione fisicamente incoerente
  (una cattedrale non decade in 0,6 s); il decadimento della sola coda resta quello richiesto.
- **EDT**: nei modelli Hall e Cathedral l'EDT supera il T60 (es. Cathedral 75 % a 2 s: EDT 3,7 s)
  perché la coda inizia dopo il tempo di mixing e l'energia "cresce" prima di decadere: il riverbero
  percepito durante la musica (primi ~15 dB, Griesinger) risulta più lungo del T60 impostato. Room,
  Chamber, Plate e Ambience hanno EDT vicino al T60. Da affinare (offset della coda, diffusione).
- **Densità**: Plate raggiunge una densità d'eco normalizzata di 0,9 in 7–21 ms (come progettato),
  Room/Ambience in 24–59 ms, Chamber in 51–79 ms, Hall in 91–177 ms, Cathedral in 177–288 ms. Per le
  sale la crescita è più lenta del tempo di mixing percettivo di Lindau (es. Hall 50 %: ~70 ms):
  margine di miglioramento con più diffusione iniziale (velvet noise, roadmap).
- **Stereo**: la coda tardiva è fortemente scorrelata (IACC 0,01–0,09 nella maggior parte dei casi)
  grazie alle uscite ortogonali della rete; le riflessioni iniziali delle sale grandi sono invece molto
  correlate (IACC early 0,58–0,83) perché due microfoni distanziati al massimo 1 m ricevono riflessioni
  quasi simultanee da pareti lontane. È un limite noto del modello attuale (roadmap: spaziatura legata
  alla dimensione o ricevitori direzionali). Plate non ha riflessioni discrete (IACC ≈ 0,05 da subito).

## 5. Test automatici (stato alla release)

50 casi Catch2 (oltre 5,9 milioni di asserzioni) superati: fondamenta DSP, FDN (precisione del T60,
contrattività, stabilità con parametri casuali, freeze), riflessioni e diffusione, delay/ping-pong/
chorus/flanger, motore e grafo (invarianza al blocco, analisi di stabilità, Cycle Guard, assenza di
allocazioni), modelli d'algoritmo, parametri. A questi si aggiungono i test del plug-in e dei preset
descritti in [PRESETS.md](PRESETS.md).
