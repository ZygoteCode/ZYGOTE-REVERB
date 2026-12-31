# ZYGOTE REVERB — Protocollo di misura

Strumenti: `zygote_reverb_render` (rendering offline del motore reale, stessi parametri del plug-in),
`zygote_reverb_perf` (costo CPU), harness Python `Research/Python/zr` (metriche), script
`Research/Python/validate_models.py` (validazione dei modelli). I risultati sono in
[VALIDATION.md](VALIDATION.md). Nessun confronto con prodotti commerciali è pubblicato senza misure
condotte con lo stesso materiale e lo stesso protocollo (sezione 6).

## 1. Risposta all'impulso

- Impulso unitario a t = 0 su entrambi i canali, 48 kHz, dry escluso (`dry=-60`), uscita wet a 0 dB.
- Durata: 1,6 T60 + 0,8 s (il motore non ha rumore di fondo: il pavimento numerico è sotto −140 dB, quindi
  nessuna compensazione del rumore — Lundeby — è necessaria per i rendering).
- Inizio (onset): primo campione entro 20 dB dal picco (ISO 3382-1).
- Modulazione a 0 per le misure di decadimento (la modulazione dei ritardi rende il decadimento
  leggermente impreciso, effetto documentato in letteratura); misure separate con modulazione attiva.

## 2. Metriche (ISO 3382-1 e letteratura)

| Metrica | Definizione implementata | JND (ISO 3382-1) |
|---|---|---|
| EDC | integrazione all'indietro di Schroeder, normalizzata a 0 dB | — |
| EDT | regressione lineare dell'EDC tra 0 e −10 dB, estrapolata a 60 dB | 5 % |
| T20 / T30 | regressione tra −5 e −25 / −35 dB | 5 % |
| C50 / C80 | `10 log10(E[0,te)/E[te,∞))` | 1 dB |
| D50 | `E[0,50 ms)/E[0,∞)` | 0,05 |
| Ts | `Σ t h² / Σ h²` | 10 ms |
| T30 per ottava | filtri di Butterworth d'ottava (solo in avanti) 125 Hz – 8 kHz | 5 % |
| Densità d'eco normalizzata | Abel & Huang (AES 2006): frazione di campioni oltre ±1 deviazione standard locale (finestra Hann 20 ms) / erfc(1/√2) | soglie percettive 0,3 / 0,7 |
| Tempo NED ≥ 0,9 | primo istante dopo l'onset con densità normalizzata ≥ 0,9 | — |
| Livello attorno al proprio decadimento (v0.7) | scarto tipico del livello ogni 20 ms da una parabola, 0,25–0,75 T30: toglie il colore dalla misura vecchia (retta) | — |
| Livello per ottava (v0.7) | lo stesso per ottava, a 20 e 100 ms, diviso per quello di un rumore della stessa banda: 1 = come il rumore | — |
| Note tenute (v0.7) | scarto fra il livello di 97 quarti di tono (Do2–Do6) e le note vicine: un orecchio, somma dei due | — |
| IACC early / late | massimo della correlazione incrociata normalizzata entro ±1 ms, finestre 0–80 ms e 80 ms – fine | — |

Le funzioni sono verificate contro decadimenti analitici (`Research/Python/tests/test_metrics.py`):
T20/T30 di rumore esponenziale entro il 3–4 %, C50/C80/D50/Ts/EDT esatti su un esponenziale puro,
densità d'eco ≈ 1 sul rumore gaussiano e ≈ 0 su click radi, correlazione 1 / ≈ 0; dispersione, ripetizioni, *evenness* e *gap* su rumore
bianco e scuro, su un'eco nota e su un treno di raffiche.

## 3. Criteri d'accettazione

- **Decadimento**: T30 misurato entro il 5 % (JND ISO) del T60 richiesto, banda per banda quando il
  decadimento a tre bande è attivo, escluse le bande in cui il prodotto banda × tempo è troppo piccolo
  per una misura affidabile (B·T < 16).
- **Stabilità**: uscita limitata con parametri casuali, freeze senza crescita, grafi con cicli limitati
  dal Cycle Guard (test automatici).
- **Real-time**: zero allocazioni nel processing; uscita identica per ogni dimensione di blocco.

## 4. Strutture e densità

Per ogni modello: numero di linee effettivo (regola di Schroeder), tempo di raggiungimento di una densità
d'eco normalizzata di 0,9, correlazione interaurale delle riflessioni e della coda (le uscite della rete
sono progettate per essere scorrelate).

## 5. CPU

`zygote_reverb_perf`: blocchi stereo di 512 campioni, 20 s di rumore, miglior tempo su 3 esecuzioni,
in percentuale del tempo reale di un core, a 44,1 / 48 / 96 / 192 kHz, per configurazioni tipiche e per il
caso peggiore (i sette nodi algoritmici attivi, chorus a 8 voci). Nodo CONV (v0.2): solo CONV nel grafo,
IR di rumore decrescente da 0,5 / 2 / 5 / 10 s stereo, 10 s true stereo e ibrido, 10 s di rumore, miglior
tempo su 2 esecuzioni; distribuzione dei tempi per blocco (media, 99,9° percentile, massimo) con blocchi
di 32 / 64 / 512 campioni e IR stereo di 10 s a 48 kHz, per rilevare picchi di CPU.

Confronto fra versioni (v0.4): la macchina di sviluppo è condivisa, quindi il tempo reale non è
affidabile. Si confronta il **tempo di CPU del processo** dei due binari di rendering sullo stesso segnale,
alternandoli (3 giri, minimo), sottraendo il costo d'avvio con un rendering breve.

## 5b. Convoluzione e ibrido

`Research/Python/validate_convolution.py` (con `zygote_reverb_render --ir`): (1) esattezza e latenza —
IR stereo casuale scritta in WAV, resa dal nodo CONV con impulso unitario e confrontata campione per
campione con l'IR dopo l'elaborazione del plug-in (trim d'onset, fade di 20 ms, energia unitaria);
(2) ibrido contro convoluzione completa per le cinque IR incorporate naturali — T30 ed EDT a banda larga,
T30 d'ottava (125 Hz, 1 kHz, 8 kHz), energia per ottava dopo 100 ms; (3) figura delle EDC
(`docs/images/conv_hybrid_edc.png`).

## 6. Confronti con altri prodotti

### 6.1 Misure alla pari (v0.5)

`Tools/BenchHost` (`zygote_reverb_bench`) è un host VST3 senza interfaccia: rende un segnale attraverso un plug-in installato con
le regolazioni indicate. `Research/Python/zr/bench.py` e `compare_products.py` misurano **solo l'audio in uscita**, con lo
stesso metodo per tutti:

1. impulso su entrambi gli ingressi; il decadimento di ogni prodotto è tarato finché il T30 misurato è entro il 3 % dello stesso
   obiettivo (2 s per hall e plate, 1 s per room e ambience), modulazione al minimo;
2. dispersione spettrale della coda, ripetizione, densità d'eco, livello della somma in mono, latenza dichiarata; dalla v0.6 anche
   *evenness*, *gap* e ripetizione a tono tolto (sotto);
3. click: salto istantaneo di un controllo su un tono a 1 kHz, residuo sopra 6 kHz;
4. facoltativo (`--no-cpu` lo esclude): tempo di CPU del processo.

| Misura della coda (finestra da 0,25 a 0,75 T30) | Definizione | Rumore ideale |
|---|---|---|
| Dispersione (*spread*) | deviazione standard dello spettro, tolto il decadimento, attorno alla media su 200 Hz, 100 Hz – 8 kHz | 5,54 ± 0,06 dB |
| Ripetizione | massima autocorrelazione normalizzata fra 2 e 100 ms | 0,02 |
| Ripetizione a tono tolto | la stessa dopo aver spianato lo spettro per terzi d'ottava: solo ciò che ritorna davvero | 0,03 |
| *Evenness* | deviazione standard del livello a passi di 20 ms attorno alla retta del decadimento | 0,1–0,3 dB, secondo il tono |
| *Gap* | il passo più basso sotto quella retta | −0,2 … −0,7 dB |

La dispersione vale solo insieme alle ultime due: un treno di raffiche separate da silenzi ha uno spettro medio persino più liscio del rumore
(5,41 dB nel test del banco) e non è una coda. `compare_products.py --rescore` rimisura i file salvati con le metriche di oggi.

Le regolazioni dei prodotti (`Research/Bench/local`) e i rendering restano sulla macchina e non sono nel repository. Nessun
prodotto di terzi viene analizzato all'interno, copiato o imitato.

### 6.2 Ascolto (protocollo, non ancora eseguito)

Stesso materiale e durata, livelli allineati in loudness, impostazioni documentate, ascolto controllato (MUSHRA o confronto a
coppie), attributi: naturalezza, densità, levigatezza, chiarezza, immagine stereo, transitori, modulazione, decadimento,
bilanciamento spettrale, artefatti. Nessuna IR commerciale senza licenza; nessuna dichiarazione di superiorità basata su un
singolo ascolto.
