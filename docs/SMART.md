# ZYGOTE REVERB — Controlli intelligenti

Stato: **implementato** nella v0.3. Codice: `Source/DSP/Dynamics/SmartControls.*` (`SmartProcessor`),
`Source/DSP/Analysis/TailAnalysis.*` (analisi della coda), `Source/Plugin/TailAnalyzer.*` (thread di
lavoro), il bus sidechain in `Source/Plugin/PluginProcessor.*`; interfaccia in `Source/GUI/SmartPanel.*`
e nella pagina TAIL di `Source/GUI/EqPanel.*`. Test: `Tests/Unit/SmartTests.cpp`,
`Tests/Unit/TailAnalysisTests.cpp`, i casi "sidechain" e "tail analysis" di
`Tests/Integration/PluginTests.cpp`, il test dell'host VST3 con il bus sidechain attivo. Ricerca: report
[EQ di riverbero e controlli intelligenti](research/reports/EQ%20di%20riverbero%20e%20controlli%20intelligenti.md).

## 1. Principi

La specifica (§13) chiede controlli che aiutino senza trasformare il riverbero in un compressore e
senza reagire in modo casuale. Le regole seguite:

1. **Spento a zero, esattamente**: ogni stadio con quantità 0 non tocca il segnale (verificato dai test
   bit a bit); un valore residuo minuscolo dopo un rilascio è riportato a 0.
2. **Mai dentro un loop di feedback**: tutti gli stadi agiscono sull'alimentazione dei nodi o sul bus
   wet; nessuno cambia guadagni di loop, quindi l'analisi di stabilità del grafo resta valida.
3. **Rilevatori chiari e deterministici**: inviluppi con tempi dichiarati, soglie fisse documentate,
   nessuna "AI" e nessuna decisione nascosta.
4. **Il segnale secco non si tocca**: ducking, guardia e chiarezza agiscono solo su ciò che entra nel
   riverbero o ne esce.
5. **Scelte di progetto rispetto ai brevetti** (segnalazione, non parere legale): il ducking è a banda
   piena (i brevetti attivi riguardano il ducking multibanda guidato da un altro segnale); gli stadi
   selettivi in frequenza sono guidati solo dal segnale che elaborano (il feed o il bus wet), mai da un
   altro segnale; nessun "unmasking" automatico.

## 2. Reverb ducking

Riduce il riverbero mentre la sorgente suona e lo lascia fiorire nelle pause.

- **Rilevatore**: picco di max(|L|, |R|) della chiave con attack (0,1–100 ms, predefinito 5 ms), hold
  (0–500 ms, predefinito 50 ms) e release (20–2000 ms, predefinito 300 ms); i valori predefiniti
  seguono la pratica pubblicata (attack 1–5 ms, release 150–300 ms).
- **Curva**: sopra la soglia (−60…0 dB, predefinita −24 dB) la riduzione cresce linearmente fino al
  range (0–24 dB) nei 12 dB successivi, con ginocchio morbido di 6 dB; il guadagno è levigato (3 ms)
  per non produrre click. Range e soglia nuovi scivolano senza spigoli (v0.6).
- **Chiave**: l'ingresso del plug-in oppure il **bus sidechain** (mono o stereo, disattivato di
  predefinito). Se la chiave sidechain è scelta ma nessun bus è collegato, il ducking usa l'ingresso e
  il pannello SMART e la riga di stato lo dicono. Se il bus è collegato ma non porta segnale per più di
  1 s, il pannello lo segnala (alcuni host collegano bus vuoti). Il sidechain è letto prima della copia
  dell'ingresso mono, che negli host con ingresso mono condivide il canale con l'uscita destra.
- **Destinazione**: tutto il bus wet, i soli nodi di riverbero (early, late, convoluzione) oppure solo
  il campo tardivo (late e convoluzione: le prime riflessioni conservano il senso dello spazio). La
  destinazione predefinita è il campo tardivo, come suggerito dalla ricerca.

Limiti noti: alcuni host passano come sidechain una copia dell'ingresso o l'uscita del plug-in stesso;
il plug-in non può distinguerlo da una chiave vera. Nessuna fonte pubblicata dà valori di riferimento
per l'hold.

## 3. Guardia dei transienti

Attenua l'ingresso dei nodi early, late e convoluzione sugli attacchi, così colpi di batteria e
plosive non "schizzano" nel riverbero; i suoni sostenuti non sono toccati. Latenza zero.

- Due inseguitori di picco dell'ingresso: veloce (attack 0,2 ms, release 8 ms) e lento (20 ms /
  150 ms). Quando il veloce supera il lento di più della soglia (12 dB a sensibilità 0, 3 dB a 100 %)
  il guadagno scende, in proporzione all'eccesso sui 6 dB successivi, fino alla quantità impostata
  (0–24 dB); attacco istantaneo, ritorno esponenziale con il tempo di recupero (10–500 ms).
- Su un suono sostenuto i due inseguitori restano vicini: nessuna azione (test: un seno stabile non è
  mai attenuato; una serie di click sì).

Principio: due inviluppi a confronto (prior art scaduta, Waves US 8,634,568 e Coding Technologies
US 2006/0053018, come riportato dalla ricerca).

## 4. Chiarezza vocale

Nessuna curva EQ universale: due stadi dinamici che reagiscono solo quando serve.

- **De-esser sull'alimentazione del riverbero**: split complementare alla frequenza scelta
  (3–12 kHz); la banda alta è ridotta fino alla quantità impostata (0–18 dB) quando la sua quota sul
  feed supera −10 dB (1,5 dB di riduzione per dB di eccesso; attack 0,5 ms, release 40 ms); sotto
  −100 dBFS il rilevatore tace. Il suono secco conserva le sue sibilanti; il riverbero no.
- **Tamer dei medio-bassi sul bus wet**: la potenza RMS di una banda (passa-banda Q 1 alla frequenza
  scelta, 120–800 Hz) è confrontata con la quota che avrebbe in un rumore rosa
  (10·log10(ottave/10)); l'eccesso oltre 3 dB comanda un taglio a campana dinamico (1 dB per dB, fino
  alla quantità 0–12 dB), aggiornato ogni 16 campioni.

## 5. Damping spettrale adattivo

Stesso meccanismo del tamer, su una regione scelta (100 Hz–12 kHz, Q 0,3–8): la soglia d'eccesso va da
12 dB (sensibilità 0) a 2 dB (100 %), il taglio arriva alla profondità impostata (0–18 dB) con attack
(1–200 ms) e release (20–2000 ms). Reagisce all'equilibrio della coda, non a un tempo fisso: un
riverbero già equilibrato non viene toccato. Il decadimento adattivo (cambiare il T60 in base al
segnale) è stato escluso dalla v0.3 perché richiederebbe il meccanismo del decay EQ per linea dentro
un loop dipendente dal segnale (vedi la segnalazione brevettuale in [EQ.md](EQ.md) §10).

### 5.1 Adaptive Decay (v0.5)

*Damping Mode* sceglie dove agisce lo stesso rivelatore. *Wet EQ*: taglia la banda sul bus wet, come nella v0.3. *Decay*:
accorcia il **decadimento** della banda dentro la rete. Il taglio c (dB) diventa un moltiplicatore del T60

    m = 10^(−c/20),   0,2 ≤ m ≤ 1

su una terza banda parametrica interna, livellato nel dominio logaritmico in 150 ms e riprogettato al massimo ogni 50 ms
quando si è mosso di almeno il 3 %. Il passo è fisso (5 ms) e conta i campioni, non i blocchi dell'host: lo stesso suono con ogni
dimensione di blocco. Quando il nodo si azzera riparte dal decadimento impostato. Può solo accorciare: ogni progetto intermedio resta contrattivo e la dimostrazione di
stabilità della rete non cambia. Un tono a 2,5 kHz che risuona in una coda di 2,5 s è 35 dB più basso fra 0,5 e 2 s dopo la
fine dell'ingresso; altrove −0,6 dB.

## 6. Analisi spettrale della coda

Trova le frequenze che nella coda della regolazione corrente **suonano più forti o più a lungo** del
loro intorno e permette di intervenire su quella regione (specifica §13.5).

### 6.1 Cosa viene analizzato

Il pulsante ANALYSE TAIL (pannello EQ, pagina TAIL) fa renderizzare la risposta all'impulso della
regolazione corrente da un thread di lavoro (`ConvolutionManager::renderCapture`: bus wet, true stereo,
fino a 10 s, tagliata a −100 dB); il thread audio non è coinvolto. Le energie dei quattro canali si
sommano (polarità opposte non si cancellano). Dalla v0.4 il rendering comprende il **nodo di
convoluzione** (con l'IR in uso) e lascia fuori controlli intelligenti, ducking e freeze: nella v0.3 la
guardia dei transienti, a 12 dB, rendeva la risposta più debole di 12 dB.

**Analisi continua (v0.4)**, selettore accanto al pulsante, salvato con la sessione:

| Modo | Cosa analizza |
|---|---|
| LIVE OFF | solo su richiesta |
| SETTING | la regolazione, di nuovo ogni volta che cambia e resta ferma 0,35 s (parametri o IR) |
| AUDIO | la coda **realmente suonata**: quando l'ingresso tace (< −80 dBFS da 30 ms) l'uscita del plug-in è il solo wet; `TailRecorder` la registra (0,6–4 s) e la passa al thread di lavoro |

`TailRecorder` scrive dal thread audio in un buffer preallocato; un solo stato atomico ne passa la
proprietà al lettore: nessun lock, nessuna allocazione. L'analisi gira solo mentre la pagina è aperta.

### 6.2 Algoritmo

1. Spettri a breve termine con finestra di Hann di ~85 ms (4096 punti a 48 kHz, potenza di due
   scalata con la frequenza di campionamento: risoluzione sempre sotto 12 Hz), hop 1/4.
2. Analisi da 80 ms dopo il picco d'energia (dopo il tempo di mixing) finché l'energia a banda larga
   resta entro 60 dB dall'inizio; servono almeno 6 frame, altrimenti la coda è "troppo corta".
3. Per ogni frame e ogni bin: livello in dB (pavimento 100 dB sotto il massimo del frame) meno la media
   in dB dell'intorno di ±1/6 d'ottava, esclusi i 2 bin per lato attorno al bin stesso
   ("prominenza").
4. Per ogni bin: **intensità** = mediana della prominenza sui frame; **persistenza** = frazione di frame
   con prominenza ≥ 6 dB; **decadimento** = T60 dalla retta ai minimi quadrati sull'energy decay relief
   (integrazione all'indietro) tra 0 e −25 dB; **T60 dell'intorno** = mediana dei T60 nell'intorno.
5. Candidati: massimi locali dell'intensità (≥ 3 dB) che spiccano con persistenza (intensità ≥ 6 dB e
   persistenza ≥ 50 %) oppure che decadono chiaramente più lentamente dell'intorno (rapporto ≥ 1,35 con
   persistenza ≥ 25 %). Frequenza per interpolazione parabolica, larghezza a −3 dB.
6. Al massimo 8 risultati, uno per ±1/6 d'ottava, dal più affidabile.

### 6.3 Punteggio di affidabilità

`confidenza = persistenza × (0,5·P + 0,3·D + 0,2·R²)`, con P = (intensità − 3)/12, D = (rapporto dei
T60 − 1)/0,6 (entrambi limitati a 0…1) e R² la bontà del fit del decadimento. È un punteggio euristico
in 0…1, non una probabilità: dice quanto il risultato è netto, persistente e coerente.

### 6.4 Interventi

Per ogni risonanza trovata:

- **CUT IN LATE EQ**: una campana nella prima banda libera dell'EQ LATE alla frequenza trovata, guadagno
  −min(max(intensità/2, 3), 12) dB, Q = frequenza/larghezza limitato a 2…16 (riduzione statica della
  regione in ogni momento della coda);
- **SHORTEN DECAY**: una banda decay parametrica libera alla frequenza trovata, moltiplicatore =
  T60 dell'intorno / T60 della risonanza (0,1…1), Q = frequenza/(2·larghezza) limitato a 1…12 (la
  regione decade come il suo intorno: cambia la durata, non il livello).

Entrambi passano per i parametri (gesture d'automazione incluse) e si possono annullare dall'host.
Le risonanze compaiono anche nel display EQ come linee tratteggiate numerate; quando la regolazione
cambia dopo l'analisi, il pannello lo dice e i marcatori si attenuano.

![Pagina TAIL del pannello EQ con una risonanza trovata](images/ui_tail_analysis.png)

### 6.5 Comportamento misurato

| Caso | Risultato |
|---|---|
| Seno a 1234 Hz, T60 4 s, nascosto inizialmente 25 dB sotto un rumore con T60 1,5 s | 1234,2 Hz, T60 3,88 s contro 1,5 s dell'intorno, intensità +34,7 dB, confidenza > 0,5 |
| Rumore che decade senza risonanze (5 semi, T60 1,4–2,2 s) | nessun risultato |
| Polarità opposta su due canali | risultato identico al canale singolo |
| 44,1 / 96 / 192 kHz | risonanza trovata entro 2 bin |
| Hall predefinito, plate 8 linee senza diffusione, ambienti minimi senza modulazione | nessun risultato (code dense e uniformi per progetto) |
| Banda decay ×3 a 900 Hz (Q 8) su hall predefinito | 908 Hz, T60 6,5 s contro 3,4 s dell'intorno, confidenza 0,78 |
| Campana statica +12 dB a 1500 Hz (Q 12) sull'EQ LATE | 1493 Hz, intensità +8,2 dB, nessuna anomalia di decadimento, confidenza 0,33 |

### 6.6 Limiti

Il modo AUDIO ha bisogno di pause: senza silenzi dell'ingresso non c'è una coda da ascoltare, e il
materiale suonato decide quali frequenze sono state eccitate. Le soglie (6 dB, 1,35×, persistenze) sono scelte di
progetto verificate sui casi sopra, non soglie percettive pubblicate.

## 7. Freeze Modulation

Con Freeze completamente inserito, l'FDN congela anche i valori degli LFO di modulazione delle linee:
la coda congelata non deriva in intonazione (niente chorus residuo). L'opzione è nel pannello Reverb;
spenta, il freeze resta quello della v0.2.

## 8. Telemetria e interfaccia

Il motore pubblica a ogni blocco la riduzione massima di ogni stadio (ducking, guardia, de-esser,
medio-bassi, damping) e lo stato della chiave; il pannello SMART la mostra come barre di riduzione in
dB con un rilascio visivo di 18 dB/s, insieme allo stato del sidechain (ingresso, collegato, collegato
ma muto, non collegato con ripiego sull'ingresso).

## 9. Costo e real-time

Nessuna allocazione, lock o I/O nel callback (verificato contando le allocazioni con tutti gli stadi
attivi). Gli stadi spenti non calcolano nulla; dalla v0.4 logaritmi ed esponenziali dei rivelatori sono
approssimazioni accurate a 10⁻⁹ dB (`FastMath.h`) e si calcolano solo quando possono cambiare il risultato.
Portare a zero Duck Range, Transient Guard o De-Ess rilascia la riduzione in 20 ms prima di spegnere lo
stadio; anche Duck Target sfuma. Dalla v0.6 (motore *Current*) i tagli dinamici di *Mud* e del damping seguono il loro guadagno campione per
campione invece che a passi di 16, e un taglio che cambia frequenza o Q passa in dissolvenza dal vecchio posto al nuovo. L'analisi della coda gira solo su un thread di lavoro,
si rifiuta se è già in corso, e il thread viene atteso alla distruzione del processore.
