# ZYGOTE REVERB — Diario di sviluppo

Registro cronologico delle decisioni, dei risultati misurati e dei problemi incontrati. Le voci non
vengono riscritte: le correzioni successive compaiono come nuove voci.

## 2026-12-20 — Avvio del progetto

- Progetto separato da ZYGOTE COMP (repository e cartella propri); dallo stesso sono stati copiati solo
  gli script di build, le opzioni del compilatore e, più avanti, lo stile grafico.
- Licenza: AGPL-3.0-only, come gli altri plug-in ZYGOTE (JUCE usato con l'opzione AGPLv3).
- Dipendenze fissate: JUCE 9.0.7, Catch2 v3.16.1 (copiate dalla cartella External di ZYGOTE COMP, stesse
  versioni scaricate da GitHub).
- **M1 avviata:** sei filoni di ricerca paralleli (acustica e percezione; FDN e riverbero algoritmico;
  convoluzione, IR e ibrido; delay e modulazione; EQ, stabilità del routing, spazialità e funzioni
  intelligenti; lamentele degli utenti, concorrenti e licenze). Le note finiscono in
  `docs/research/research_notes/`, la sintesi in `docs/research/reports/` e poi in `docs/RESEARCH.md`.
- **M2 completata (fondamenta DSP):** FFT complessa e reale radix-2, linee di ritardo a potenza di due con
  letture frazionarie lineare / Hermite cubica / Lagrange di 3° ordine, biquad RBJ in doppia precisione,
  SVF TPT, smoother esponenziale e lineare con atterraggio esatto, generatore xoshiro128** con seme,
  LFO multi-forma con modulazione casuale riproducibile.
- Test: 15 casi, 2 344 721 asserzioni, tutti superati. Riferimenti analitici o algoritmi ingenui
  (DFT O(N²), errore d'interpolazione su sinusoide, guadagni definitori dei filtri, stabilità su griglie di
  parametri, assenza di allocazioni).
- Problema trovato e corretto nel test (non nel filtro): la misura del guadagno a regime col picco dei
  campioni sottostimava di ~0,1 dB a 3 kHz (16 campioni per periodo, il campione massimo non coincide con
  la cresta). Verificato con SciPy che filtro e risposta analitica coincidono; il test ora usa l'RMS su un
  numero intero di periodi.

## 2026-12-20 — Motore completo, plug-in, preset, misure (v0.1.0)

- **M1 chiusa:** sei note di ricerca (in inglese, con etichette di evidenza) e sintesi in italiano in
  `docs/research/reports/` → `docs/RESEARCH.md`.
- **M3/M6/M7:** FDN con matrici ortogonali e decadimento a tre bande; riflessioni iniziali a sorgenti
  immagine; diffusori allpass; delay, ping-pong, chorus, flanger; motore ZUSTE con grafo ZUEIM valutato
  campione per campione e analisi di stabilità del piccolo guadagno; Cycle Guard e protezione d'uscita.
- **Difetti trovati e corretti prima del rilascio:**
  - feedback del chorus: la somma panoramicata di 8 voci supera 1 a bassa frequenza (anello 1,4 a
    fb 0,7) — trovato con l'analisi dei bound, ora si riporta la media delle voci; test dedicato;
  - analisi di stabilità: l'iterazione di potenza semplice non converge sui cicli di due nodi (matrice
    periodica) — ora si itera su G + I; e il `reset()` del motore cancellava il report di stabilità;
  - Cycle Guard: limitare solo gli archi di ritorno lasciava l'uscita a +44 dBFS in un grafo instabile
    estremo — ora monitora anche le uscite dei nodi nel ciclo, più la protezione d'uscita;
  - preset di routing "Experimental": dichiarato "non garantito" dal display GRAPH (ρ = 1,105, il bound
    della coda è dominato dalla linea più corta) — mandata ridotta, ora ρ ≈ 0,88;
  - test del filtro: il picco campionato sottostimava il guadagno a 3 kHz (misura corretta con l'RMS).
- **Plug-in:** VST3 + Standalone, editor nello stile di ZYGOTE COMP, 148 parametri (92 fissi + 56
  mandate) generati da una specifica unica JUCE-free.
- **Preset:** 182 in 15 categorie, generati da una tabella Python validata sulla specifica dei parametri;
  caricati e resi tutti dal test d'integrazione; T30 misurato per ognuno in PRESETS.md.
- **Misure:** T30 entro ±1 % del T60 impostato (2–5 s, tutti i modelli); per banda entro ~5 %; coda
  scorrelata. CPU: prima misura 5,35 % di un core (Hall, 44,1 kHz) → 3,19 % dopo aver portato gli LFO a
  frequenza di controllo (le funzioni trigonometriche per campione dominavano) e saltato lo smoothing
  delle mandate quando fermo.
- **Test:** 50 casi DSP, 5 d'integrazione plug-in, 3 di hosting VST3 reale: tutti superati.

## 2026-12-20 — Convoluzione, ibrido, IR sintetiche (v0.2.0)

- **M5:** convoluzione partizionata non uniforme a latenza zero (testa FIR di 64 tap, segmenti 64 / 512 /
  4096 con prodotto-accumulo distribuito sul periodo), true stereo, cambio di IR con warm-up e crossfade
  di 50 ms senza perdere la coda, IR fino a 10 s a qualsiasi frequenza. Strumenti IR: ricampionamento
  sinc-Kaiser, trim/start/lunghezza/fade/reverse/normalizzazione, analisi (T30, EDT, T30 d'ottava,
  tempo di mixing, correlazione). 12 IR sintetiche velvet-noise. Modalità ibrida con coda FDN accordata
  (decadimento dai T30 d'ottava, livello in tre bande misurato su una resa). Nodo CONV nel grafo ZUEIM
  (8 nodi, 72 mandate), 15 parametri nuovi, pannello CONVOLUTION con display IR, cattura del riverbero
  algoritmico in IR true stereo, 19 preset nuovi (201 in tutto).
- **Difetti trovati e corretti durante la v0.2:**
  - IR sintetiche: la banda media aveva pendenze di 2° ordine a 4 kHz e "colava" nella banda alta (T30
    alto misurato 1,39 s invece di 1,0 s; riprodotto in Python, confermato azzerando la differenza di
    decadimento) — ora banco complementare a fase zero (Butterworth 4° ordine avanti-indietro) e analisi
    sulle ottave centrali, lontano dai crossover;
  - larghezza delle IR sintetiche: i pesi √((1±ρ)/2) davano correlazione 0,5 a width 100 % — ora a = √ρ,
    b = √(1−ρ);
  - `reset()` del motore di convoluzione azzerava FDL fino a 30 MB sul thread audio — ora maschera di
    validità; un reset durante un cambio teneva il kernel vecchio — ora il più recente;
  - `prepare()` a una nuova frequenza manteneva un kernel costruito per la vecchia — ora lo scarta;
  - nomi delle mandate verso l'uscita: "… > Input" fin dalla v0.1.0 (l'indice 8 è sia la riga
    dell'ingresso sia la colonna dell'uscita) — ora "… > Output" (ID invariati);
  - analisi: le IR velvet non raggiungono mai densità d'eco 0,9 — ora dichiarate "sparse" invece di un
    tempo di mixing vuoto;
  - generatore della documentazione dei preset: ignorava i preset con il solo nodo CONV;
  - picchi di CPU: fino a 4 FFT da 8192 punti nello stesso campione ogni 4096 (blocco da 64 campioni a
    450–630 µs contro ~200 µs di media) — ora FFT d'ingresso, prodotto-accumulo e IFFT d'uscita in istanti
    separati del periodo (posizione peggiore ~100 µs);
  - `setSettings()` ricalcolava a ogni blocco il guadagno d'anello massimo dell'FDN (78 µs, fin dalla
    v0.1) — ora in cache (0,9 µs);
  - misure di CPU sulla macchina condivisa con altre compilazioni: stima robusta (mediana per posizione
    nel ciclo) e variabilità tra esecuzioni dichiarata in VALIDATION §1.
- **Misure:** uscita del nodo contro IR elaborata −135 dB d'errore, latenza zero; ibrido contro
  convoluzione completa: T30 entro 0–6 %, energia tardiva per banda entro ±0,9 dB, EDT 8–20 % più corto
  (limite dichiarato). CPU a 48 kHz: 2,2–3,5 % di un core per IR stereo da 0,5 a 10 s, 5,5 % per 10 s
  true stereo; blocco da 64 campioni più pesante del ciclo 104 µs (VALIDATION.md §1 e §6).
- **Test:** 79 voci CTest (69 casi DSP, 7 d'integrazione plug-in, 3 di hosting VST3), tutte superate.


## 2026-12-20 — Sistema EQ e controlli intelligenti (v0.3.0)

- **Ricerca:** tre filoni paralleli (EQ grafico e parametrico; decay EQ, feedback EQ e modulation EQ;
  controlli intelligenti), note in `docs/research/research_notes/EQ di riverbero e controlli intelligenti/`,
  report di sintesi in `docs/research/reports/`, addendum in RESEARCH.md. Segnalazioni brevettuali
  (DTS US 10,243,534 per il decay EQ per linea, TI US 7,676,048 per l'EQ grafico compensato; Harman,
  Apple e iZotope/NI evitati per progetto) riportate al titolare prima della release.
- **M4:** bande SVF equivalenti a RBJ (10 tipi, 5 modi stereo, levigatura e crossfade); EQ parametrici
  per ingresso, early, late, delay e uscita (8 bande) inclusi nei bound di stabilità del grafo; EQ grafici
  10/15/31 bande ISO progettati ai minimi quadrati sulla matrice d'interazione (Q con regola pre-distorta,
  2 raffinamenti) su ingresso e uscita; decay EQ a due stadi per linea (10 bell d'ottava + 2 bande
  parametriche, guardia di contrattività); feedback EQ a 3 bande nei loop di delay e ping-pong con
  limite del feedback dal picco del loop; modulation EQ (crossover Linkwitz-Riley nel chorus, miscela di
  due pettini nel flanger).
- **M8:** ducking a banda piena con chiave dall'ingresso o da un bus sidechain (nuovo, opzionale),
  destinazioni wet / nodi di riverbero / solo campo tardivo; guardia dei transienti a latenza zero;
  de-esser del feed e tamer dei medio-bassi; damping adattivo; Freeze Modulation; analisi spettrale
  della coda con interventi su EQ LATE e decay EQ.
- **M9:** display EQ unificato a due pannelli (risposte in dB, decay EQ come moltiplicatore di T60) con
  maniglie trascinabili, pannello EQ a 11 pagine, pannello SMART con meter di attività.
- **M10:** 49 preset nuovi costruiti sulle funzioni della v0.3: **250 preset** (obiettivo della specifica).
- **Difetti trovati e corretti durante la v0.3:**
  - EQ grafico a 31 bande a 48 kHz sbagliato di 4,6 dB nel C++ ma non nel prototipo Python: il limite dei
    guadagni delle bell (±30 dB) tagliava le configurazioni alternate, che ne chiedono ~37 — ora ±48 dB;
  - ripple tra le bande fino a 8,7 dB con i punti medi pesati 0,25 — ora pesi uguali e Q pre-distorto
    (esponente 0,7): < 1,25 dB tra i centri a ±12 dB;
  - test del decay EQ sui T30 d'ottava renderizzati fuori tolleranza (250 Hz 3,57 s invece di 4,0 s): in
    una banda larga domina la componente più lenta, non l'errore del filtro — ora verifica del progetto
    per linea (entro 3 %) e T30 renderizzato in banda stretta (Q 10, entro 10–15 %);
  - limite del feedback sceso a 0,925 anche senza EQ (margine sempre applicato) — ora il margine vale
    solo sopra 0 dB di picco;
  - de-esser attivo su un tono vocale: l'attacco di una nota è brillante per natura e due inviluppi
    quasi nulli davano una "quota" senza senso — ora silenzio sotto −100 dBFS e test oltre l'attacco;
  - guardia dei transienti a −0,07 dB su un seno stabile (ripple dell'inviluppo veloce in dB) — ora
    inseguitori di picco lineari e ritorno a 0 esatto quando recuperata;
  - modulation EQ del flanger: lo split dentro il pettine spostava le notch (test "comb theory" fallito) —
    ora miscela del pettine classico con un pettine solo alti: a 100 % identico alla v0.2 campione per
    campione; nel chorus lo split complementare di 2° ordine lasciava passare abbastanza basso da limitare
    il miglioramento a 12 dB — ora Linkwitz-Riley di 4° ordine;
  - con ingresso mono e sidechain il primo canale del sidechain condivide lo slot del canale destro
    d'uscita: il sidechain è ora copiato prima della copia mono;
  - i cursori a barra disegnavano il valore sotto la barra (layout del look-and-feel pensato per le
    manopole) — ora testo sopra la barra e nessuno spazio per i cursori senza casella;
  - documentazione: ordine degli EQ d'uscita invertito rispetto al codice (il grafico viene prima del
    parametrico) — corretta, e corrette le note del pannello.
- **Misure:** EQ grafico < 1,0 dB ai centri e < 1,25 dB tra i centri a ±12 dB (10/15/31 bande, 44,1–
  192 kHz); analisi della coda: 1234,2 Hz e T60 3,88 s su un caso noto (1234 Hz, 4 s), nessun falso
  positivo su code di rumore e sulle regolazioni reali provate; costo CPU in VALIDATION.md §7.
- **Test:** 102 voci CTest (DSP, integrazione plug-in con sidechain e analisi della coda, hosting VST3
  con il bus sidechain attivo), tutte superate.
- **Release:** il titolare ha deciso di pubblicare con decay EQ ed EQ grafico nonostante le segnalazioni
  brevettuali (documentate in EQ.md §10 e nel report di ricerca). v0.3.0 pubblicata come release GitHub
  normale (non pre-release) con VST3, standalone e SHA256SUMS.

## 2026-12-21 — v0.4.0: motore nuovo, funzioni richieste, metà CPU

- **Richiesta del titolare:** 4 difetti della v0.3.0, 6 punti sul suono, 5 funzioni nuove, 2 di CPU.
- **Difetti corretti:** decay EQ che bloccava il thread audio (0,66–1,3 ms per blocco) → progetto a passi;
  lunghezza della coda comunicata all'host senza decay EQ (3,0 s contro 9,9 reali) → `TailEstimate` con decay
  EQ, pendenze, modi di freeze e nodi realmente collegati; scheda DECAY senza decay EQ → curva calcolata
  dalla stessa rete; Capture con i controlli intelligenti attivi (IR 12 dB più debole) → esclusi, insieme a
  ducking e freeze.
- **Difetti trovati lavorando:** con il nodo Tail spento il motore riprogettava i filtri a ogni blocco
  (47 µs, introdotto e corretto in questa versione); l'EQ grafico restava escluso dopo un cambio di modo
  stereo (v0.3.0); prese d'uscita che saltavano a un cambio di dimensione (trovato dal test, ora in
  dissolvenza); overflow di intero nelle FFT a pezzi (trovato dal test); pezzi del delay al contrario
  troncati quando il tempo cambia (trovato dal test); morphing che esplodeva dopo la fine dell'IR più corta
  (trovato dal test); decadimento a 8 kHz della coda ibrida troppo lungo (trovato dalle misure); click di
  52 salti di parametro su 1087, già nella v0.3.0 (trovati muovendo ogni parametro su un tono, ora 3); stadi
  del ping-pong che ripetevano audio vecchio (v0.3.0).
- **Due revisioni indipendenti del codice** prima del rilascio. La prima ha trovato 18 difetti, 17 corretti
  (il diciottesimo, le liste di scelta allungate, è dichiarato nel changelog). I gravi: convoluzione muta dopo
  una seconda `prepareToPlay` (dalla v0.2), feedback EQ stretto che faceva divergere il delay (v0.3), shelf
  matched instabili a Q alto e bande di decadimento sovrapposte sopra il guadagno unitario (nuovi). La seconda,
  sulle correzioni, ne ha trovati altri 10, tutti corretti; il grave: una banda EQ a 0 dB esatti rendeva
  indefinita la risposta e spegneva il limite di feedback (nuovo). Quasi ogni correzione ha un test, provato
  rimettendo il difetto. Test DSP anche sotto AddressSanitizer: nessun errore.
- **Scelte:** *Current* predefinito e *Classic 0.3* per sessioni e preset precedenti; nessun FMA nei kernel,
  così SSE2 e AVX2 danno gli stessi campioni; molla come IR calcolata e non come guida d'onda; morphing
  sugli inviluppi; livelli dei 250 preset compensati preset per preset con la differenza misurata.
- **Brevetti:** controllo su struttura della coda, molla, shimmer, reverse, morphing, freeze e analisi
  (RESEARCH, addendum v0.4). Una modifica al motore già pubblicato (segni fissi delle uscite).
- **Misure:** VALIDATION.md rifatto; CPU alternata v0.3.0 → v0.4.0: default 4,1 → 2,5 %, tutto acceso
  14,2 → 5,6 % (44,1 kHz), IR di 10 s a 192 kHz 43,8 → 9,5 %.
- **Non fatto:** test d'ascolto, prova nelle DAW, pluginval.

## 2026-12-22 — v0.5.0: suono senza metallo, sorgenti fisiche, controllo completo

- **Richiesta del titolare:** 9 punti sul suono, 16 funzioni, un confronto misurato con i prodotti installati; nessuna
  regressione, latenza minima, nulla che manchi.
- **Garanzia contro le regressioni:** motore *Classic 0.4* identico al bit alla v0.4.0. A ogni passo i 281 preset della v0.4.0
  resi dal programma di allora e da quello attuale, campioni confrontati: 281 su 281.
- **Suono:** ritardo totale dell'anello a 1,3 s (un modo per hertz); aggancio ibrido risolto sulla quota d'energia; EQ grafico
  con campane anche fra i centri; high cut accordato come cascata; ogni salto di controllo sotto −60 dB.
- **Aggiunte oltre la richiesta**, perché i prodotti di fascia alta le hanno: menu contestuale con le voci dell'host,
  ripetizioni intonate, accordo del riverbero a un'IR, CLAP e LV2.
- **Difetti trovati lavorando:**
  - il riposo sul silenzio non partiva se nessun controllo si era mosso, e il MIDI arrivato durante il riposo andava perso;
  - il percorso surround non aveva sidechain, registratore della coda, riposo né protezione dai denormali, e teneva una coda
    vecchia dopo il bypass: riscritto come un solo percorso con lo stereo;
  - le finestre a comparsa erano finestre a sé: chiudendo l'editor i loro pulsanti puntavano a memoria liberata — ora figlie
    dell'editor;
  - caricare un preset di routing, FLAT o disegnare un decadimento riempivano l'annulla di decine di passi — ora uno;
  - le maniglie delle bande di decadimento in dB/s non si muovevano in verticale;
  - *Experimental Network*, dichiarato garantito stabile, non lo era più dalla v0.4;
  - la prima versione di *Room Designer* metteva rumore pieno da t = 0 e tre sole bande: la nostra stessa analisi la
    dichiarava "sparsa" — riscritta con immagini per ottava, pareti diffondenti e campo diffuso statistico;
  - un salto del clock dei convertitori d'epoca lasciava −53 dB sopra 6 kHz — ora due livellamenti in serie;
  - in un preset (*Ambient Feedback*) il nuovo limite della coda superava l'unità di 0,2 dB — mandata abbassata.
- **Tre revisioni indipendenti del codice** prima del rilascio (motore; plug-in e interfaccia; convoluzione, fisica e analisi): 45
  difetti, tutti corretti o, dove è un limite, scritti nei documenti. I gravi:
  - il limite di stabilità delle riflessioni non contava la parte diffusa: un anello poteva essere dichiarato sicuro senza
    esserlo (nuovo);
  - accorciare molto il decadimento a coda accesa gonfiava i bassi di 6–13 dB, guadagno d'anello fino a 9,9 (nuovo: la dissolvenza
    dei coefficienti, allungata contro i click, attraversava più passaggi);
  - finestre di dialogo che sopravvivevano all'editor (già nella v0.4);
  - chiudere il plug-in durante il calcolo di una piastra poteva interrompere il thread a forza (nuovo);
  - il motore riposava fra un giro e l'altro di un anello di effetti lento (nuovo);
  - primo blocco in surround con il downmix nei frontali (nuovo).
  Fra gli altri: bassi mono che specchiavano l'immagine attorno al taglio, *Repeat Pitch* mosso in fretta (−5 dB sopra 6 kHz), stanze
  lunghe e assorbenti in silenzio, assistente sbagliato sopra i 48 kHz, *Adaptive Decay* dipendente dal blocco, piastra che
  perdeva metà dei modi in mono, accordo all'IR fino al doppio del vero. `ReviewTests` e `PluginReviewTests` li tengono fermi.
- **Trovati scrivendo quei test e rifacendo le misure:** la correzione tonale dava uno scatto di −38 dB quando un decadimento
  saltava (dieci bande a scalini); il taglio della Modulation EQ scattava nel chorus (dalla v0.3); la modulazione della coda non ripartiva dall'inizio dopo un `reset()` (due bounce diversi); il
  rapporto di stabilità restava quello del decadimento di prima; il percorso riflessioni → coda prendeva il pre-delay due volte
  (dalla v0.1).
- **Scelte:** convertitori con clock proprio invece di decimare la griglia dell'host; piastra e stanza come IR calcolate e
  convolute, non come elaborazione modale in tempo reale; matrice di modulazione per blocco; surround da un motore stereo
  decorrelato.
- **Decisioni del titolare (22/12/2026):** pubblicare con *Adaptive Decay* e *Physical Plate* nonostante le segnalazioni
  brevettuali ([RESEARCH.md](RESEARCH.md), addendum v0.5), come già per il decay EQ nella v0.3; nessun nome né numero di altri
  prodotti nei documenti pubblici; per ora nessuna misura di CPU.
- **Prova dei test nuovi:** fatti girare anche sul codice di prima delle correzioni; tutti quelli del motore che vi si compilano
  falliscono lì.
- **Test:** 235 voci CTest (185 della libreria DSP, 45 del plug-in, 5 dei binari costruiti nei loro host), tutte superate; libreria
  DSP pulita sotto AddressSanitizer; 281 preset della v0.4.0 identici al bit con *Classic 0.4*; 1488 salti di un controllo a suono in
  corso.
- **Release:** v0.5.0 pubblicata come release normale con VST3, CLAP, LV2, standalone, manuale PDF e SHA256SUMS.
- **Non fatto:** test d'ascolto, prova nelle DAW, pluginval, misure di CPU.

## 2026-12-23 — v0.6.0: una coda più regolare del rumore, controlli senza scatti

- **Richiesta del titolare:** il massimo possibile, senza la minima regressione, superando la concorrenza dove la v0.5 non era prima: coda di *Hall*,
  *Room* e *Plate* e click dei controlli.
- **Garanzia contro le regressioni:** motore *Classic 0.5* confrontato col programma della v0.5.0 a ogni passo: 335 preset e 160 regolazioni casuali, campioni
  identici, tranne *Bass Mono* al 100 % (difetto corretto in tutti i motori). La v0.4.0 resta verificata allo stesso modo.
- **Da dove è venuto il miglioramento.** Prima ipotesi: servono più modi. Il calcolo degli autovettori dice altro: nella rete a una matrice i modi sono
  eccitati in modo molto disuguale (8 dB), e aggiungerne cambia poco. Prototipi in Python di sei topologie; scelta la catena chiusa di
  strati passa-tutto a due corsie, 1 dB ([RING_THEORY.md](RING_THEORY.md)).
- **Oltre il rumore.** Con la catena la coda era arrivata al limite teorico del rumore (5,54 dB): scegliere un seme migliore non serviva più, la
  misura oscilla da sola di 0,06. Il passo in più è venuto dai segni delle prese: coppie complementari di Golay sulle due corsie, 5,2–5,3 dB in
  media con qualunque seme. Strade provate e scartate: leggere il segnale prima del passa-tutto (il livello ondeggia: la parte già uscita è
  contata due volte); sezioni identiche nelle due corsie (gli impulsi coincidono); passi regolari (un periodo spicca).
- **Un difetto che le metriche a banda larga non vedevano**, comune a tutte le reti con prese interne: dentro una linea gli acuti restano fermi fino
  al filtro in fondo e poi scendono di colpo. Ogni presa ora ha il tono della sua età.
- **Errori trovati strada facendo:**
  - senza perdita per banda dentro le memorie dei passa-tutto lo smorzamento degli acuti si mangiava metà del vantaggio;
  - con cambi casuali l'energia cresceva senza limite: i filtri nuovi ereditavano lo stato dei vecchi, le prese compensavano fino a +75 dB. Ora i
    filtri partono da zero e la compensazione si ferma a +2 dB;
  - con il decay EQ che accorcia una banda la coda suonava più a lungo del richiesto (0,72 s invece di 0,50): le memorie ora seguono la curva a tre
    bande e il coefficiente scende dove serve;
  - i diffusori d'ingresso senza perdite lasciavano la loro impronta nella coda; con le perdite toglievano fino a 4 dB ai decadimenti brevi, ora
    restituiti;
  - l'accordo della coda ibrida accorciava senza fine un'ottava il cui bordo lento non può scendere: correzione limitata al 35 %.
- **Difetti della v0.5 trovati e corretti:** il livello di *Bass Mono* al 100 % oscillava fra 1 e 0,999 a ogni campione (−66 dB); il pre-delay che cadeva fra due
  campioni toglieva acuti alla coda (−1,3 dB a 8 kHz, −6 dB a 16 kHz); *Freeze* abbassava le code corte fino a 3,5 dB; la rete alzava da sola le
  linee da 16 a 32, quindi *Standard* costava quanto *High*.
- **Transizioni rifatte da capo:** curve a derivata continua ovunque; EQ, rete, filtri e riflessioni non muovono più coefficienti, passano da una
  configurazione finita all'altra ([ARCHITECTURE.md](ARCHITECTURE.md) §2.8).
- **Banco di confronto:** aggiunte uniformità nel tempo e ripetizione a tono tolto. La dispersione da sola premia anche raffiche separate da silenzi
  ([MEASUREMENTS.md](MEASUREMENTS.md) §6.1).
- **Scelte:** *Wall Diffusion* al 100 % e metà delle riflessioni verso la coda come nuovi valori predefiniti (le sessioni tengono i loro); semi per modello scelti
  fra 200 su 18 regolazioni; nessuna funzione tolta, nessun parametro nuovo oltre alla voce *Classic 0.5*.
- **Decisione del titolare:** per ora nessuna misura di CPU. Le operazioni sono contate, non cronometrate.
- **Trovato in fondo:** lo script che divideva i test in quattro parti non fissava il seme dell'ordine casuale e poteva saltarne qualcuno. Con la
  copertura piena tre casi fallivano: due regole dei test da aggiornare e un difetto vero, la legge di livello ereditata dalla v0.5, per cui accorciare un
  decadimento lungo alzava la coda di 2 dB per un attimo. Ora l'energia è proporzionale al decadimento e basta.
- **Due revisioni indipendenti del codice** prima del rilascio (motore; tutto il resto): 19 difetti, tutti corretti. Quelli che c'erano già nella v0.5:
  - l'anello di delay e ping-pong poteva passare 1 mentre cambiavano il feedback EQ, i tagli o il *Freeze*: con feedback 0,98 e una banda a +24 dB, uno di
    questi alternato ogni decimo di secondo lo portava a 10³⁸ in cinque secondi;
  - il ping-pong saltava a gradini quando il tempo si muoveva piano;
  - *Reverse* partiva con il pezzo lungo quanto il tempo dell'ultimo `reset()`: anche due secondi di silenzio;
  - ciò che era regolato a riproduzione ferma sfumava dal valore di prima.

  Quelli nati in questa versione, mai usciti: valori infiniti nelle memorie con decadimenti sotto 10 ms (decadimento minimo, pendenza 0,05× e decay EQ
  insieme); linee aggiunte a riproduzione ferma mai più pulite; regolazioni perse se si torna indietro mentre l'altra rete è attesa; il cambio di rete che
  dipendeva dal blocco dell'host; i tagli dinamici che sparivano cambiando motore; EQ e pre-delay che campionavano una modulazione a 33 Hz.
- **Correzioni da correggere.** Il primo rimedio per l'anello dei delay prendeva il minore fra feedback e limite. Test verdi, ma la scansione dei salti
  ha mostrato lo spigolo dove le due curve si incrociano (−65 dB). La forma definitiva è una dissolvenza armonica, esatta a ogni campione
  ([MODULATION.md](MODULATION.md) §3). Una terza revisione, solo sulle correzioni, ne ha trovati altri cinque: il feedback che seguiva il suo controllo in un quarto
  di secondo mentre una banda cambiava di continuo; il limite in ritardo di 5 ms su un taglio che si apre (prodotto 1,16); ping-pong, convoluzione e
  riflessioni che partivano dalle regolazioni di prima. Per l'avvio ora c'è una regola sola: finché nulla ha suonato, ogni nodo riparte dalle regolazioni nuove.
- **Test:** 277 voci CTest (226 della libreria DSP, il resto del plug-in e dei binari VST3, CLAP e LV2 nei loro host), tutte superate; identità con v0.5.0 e
  v0.4.0; 1488 salti di un controllo a suono in corso. Nessun controllo della memoria: decisione del titolare.
- **Release:** v0.6.0 pubblicata come release normale con VST3, CLAP, LV2, standalone, manuale PDF e SHA256SUMS.
- **Non fatto:** test d'ascolto, prova nelle DAW, pluginval, misure di CPU.

## 2026-12-26 — Due studi su carta: la coda oltre il rumore, e dove servono le reti

- **Richiesta del titolare:** studiare dove l'intelligenza artificiale alza davvero la qualità, e come superare in modo netto le due misure della coda in cui la v0.6 è pari al rumore. Solo
  documentazione: nessun codice, nessun training. Sul computer girava un training di un altro progetto, quindi **nessuna prova è stata eseguita**: solo misure già salvate, conti a mano e
  ricerche.
- **Coda** ([EVEN_TAIL_STUDY.md](EVEN_TAIL_STUDY.md)). *Livello nel tempo* e *ripetizione* dipendono dal colore della coda e dal caso: due formule ritrovano i valori misurati partendo dal solo decadimento
  per ottava. Il rumore è già quasi il meglio possibile, tranne in un'area piccola che si può spendere dove l'orecchio sente. Un riverbero lineare e fermo non può avere insieme coda densa e note tenute uguali.
  Proposte, in ordine: misure nuove, coda calcolata per la convoluzione, prese bianche nella rete, legge d'energia per note e livello.
- **Una causa probabile, da confermare:** le prese lette nelle memorie dei passa-tutto portano un pettine (`g·q/(2·giro)`), dell'ordine giusto per la ripetizione sopra il fondo misurata nella v0.6 con code piatte.
- **Reti** ([NEURAL_STUDY.md](NEURAL_STUDY.md)). Hanno senso in due posti: scegliere che cosa entra nel riverbero, e capire quali istanti di una registrazione rivelano la stanza. Per la voce sola le reti esistono già in
  ZYGOTE REPAIR. L'assistente migliora con la legge d'energia e con poche scelte A/B, senza reti.
- **Corretto prima di scriverlo:** la prima stesura faceva dipendere il regolatore dalla lettura anticipata delle memorie; rifacendo il conto con la sola parte nota della coda il vantaggio si riduce, e ora è un miglioramento, non
  la base. Le prove d'ascolto pubblicate hanno poi cambiato l'ordine delle proposte: la grana veloce ha qualche prova, l'ondeggiamento lento nessuna.
- **Revisione indipendente** dei due testi: 37 osservazioni, quasi tutte giuste. Le più serie: una prova d'ascolto letta male (rumori spezzati su 36 altoparlanti presi per rumori interi), una proposizione vera solo per una media pesata, soglie
  delle prove in contrasto con le nostre stesse formule. Tutto corretto prima di pubblicare.
- **Note sui prodotti altrui**: fuori dal repository (`docs/private`); pubblicarle è una scelta del titolare.
- **Aspettano una decisione:** le prove senza training elencate nei due studi, a computer libero.

## 2026-12-30/31 — v0.7, primo blocco: la coda tessuta

- **Richiesta del titolare:** superare i concorrenti anche in *ripetizione* e *livello nel tempo* di Hall e Room, dove la v0.6 era alla pari con il rumore.
- **Punto di partenza:** lo studio del 26/12 diceva che una rete non può scendere molto sotto il rumore, mentre una risposta *costruita* sì. Mancava il modo di suonarla
  dal vivo con decadimento, freeze e modulazione liberi. Soluzione: una memoria di spettri che decade da sola, letta attraverso una sequenza stereo disegnata
  ([WEAVE_THEORY.md](WEAVE_THEORY.md)).
- **Un solo segnale complesso** invece di quattro risposte: l'energia della coda è la stessa da qualunque parte arrivi il suono.
- **Il disegno** è passato per sette versioni. Difetti trovati misurando, non ascoltando:
  - il criterio sulle note tenute premiava un livello un po' più basso: la sequenza partiva 1 dB sotto, e la giuntura dopo 2,8 s era un gradino;
  - i canali si somigliavano a uno scarto preciso di 16 campioni sopra gli 11 kHz: il criterio guardava uno scarto ogni tre;
  - chiedere l'uguaglianza delle note alla *somma* dei canali, che il movimento conserva, invece che a ciascuno: da 2 a 0,3 dB.
- **Difetti della memoria, trovati da prove a comandi casuali:** entrare e uscire in fretta dal freeze mentre il decadimento cambia faceva crescere l'energia (i blocchi si
  rialzavano con la curva nuova invece di quella con cui erano stati abbassati); curve di decadimento estreme lasciavano gradini a −55 dB ai bordi dei blocchi; la velocità della
  modulazione scattava.
- **Modulazione** rifatta: non più ritardi che si muovono ognuno per sé, ma una catena unitaria a ogni istante. Il livello di una nota tenuta resta fermo.
- **Test a pezzi, di nuovo.** Dividendo la serie in tre senza `--order decl` ogni pezzo mescolava i test a modo suo e qualcuno non girava mai. Ora l'ordine è fisso.
- **Garanzia contro le regressioni:** *Classic 0.6* identico al bit alla v0.6.0 pubblicata: 84 preset e 60 regolazioni casuali, 144 rese su 144.
- **Test:** 245 casi della libreria DSP e 46 del plug-in, tutti superati. CPU non misurata.

## 2026-12-31 — v0.7, secondo blocco: Prendi lo spazio

- **Richiesta del titolare:** trascinare una registrazione e ritrovarne lo spazio nelle manopole, scegliendo che cosa copiare (spazio, coda, riverbero, delay, ping-pong, chorus, flanger). Reti di ZYGOTE REPAIR
  utilizzabili; reti comunque facoltative.
- **Come è andata a finire** è in [SPACE.md](SPACE.md). Qui le strade sbagliate, perché nessuno le riprenda:
  - *Reti di REPAIR* (2,9 milioni di pesi) come suono asciutto: decadimento entro il 3–11 % con la voce, molto peggio con la musica. Una rete sei volte più piccola, che dice solo quanta parte è suono diretto e lascia
    il decadimento a una legge, fa meglio su tutto.
  - *Chiedere alla rete quando arriva la stanza*: dopo sei minuti dava a tutti la risposta media. La **freccia del tempo** — il passato spiega il presente, il futuro no — lo dice a 1 ms, senza addestramento.
  - *Insegnare all'orecchio che le ripetizioni sono suono diretto*: con molte ripetizioni prendeva anche la stanza per un'eco. Tolto.
  - *Misurare l'eco dopo aver tolto la stanza*: la maschera toglie anche pezzi d'eco, livello 6 dB troppo basso invece di 1,8. Tolto; il livello lo aggiusta l'autoascolto.
  - *Eco e stanza affiancate*: togliere l'eco a rovescio dà alla stanza ripetizioni sue, e la coda sembrava lunga il doppio o il triplo. Provati quattro rimedi; quello giusto è lasciarle e metterle nella legge, perché la loro
    energia si conosce — ma sommando prima le ampiezze di ciò che arriva insieme: nel ping-pong due strade interferiscono, e la prima formula sbagliava di quattro volte.
  - *Eco in fila con una stanza che si muove*: l'inverso, esatto per una stanza ferma, su una modulata raddoppia invece di togliere. Serve un termine libero per ottava (SPACE.md §3).
  - *Correggere il livello di eco e chorus riascoltando la copia*: il suono asciutto stimato è più «bucato» del vero, e la copia sembrava sempre più sbagliata di com'era (fino a +9 dB). La strada buona è chiederlo alla
    registrazione stessa, mettendovi un effetto **noto** a un altro ritardo: errore tipico 0,3 dB per l'eco e per il chorus.
- **Due difetti trovati riascoltandosi:** *Width* agisce su tutto il wet, delay compreso, e restringeva la copia di un'eco con tempi diversi sui due lati; una coda a −60 dB, che nessuno sente, per la verosimiglianza valeva quanto quella vera
  (ora un pavimento, e le ottave vicine decidono insieme).
- **Trappole prima dei complimenti.** 38 registrazioni senza effetti che sembrano averne (drum machine, loop, note tenute, vibrato, voci doppiate, limiter): alla prima prova 19 falsi allarmi, tutti con la stessa firma, una ripetizione senza fine. Dopo: uno, poi nessuno.
- **Le stanze vere hanno detto ciò che quelle sintetiche tacevano** (44 misurate, mai usate per addestrare): con un microfono solo la coda era giusta, ma mancavano le prime riflessioni. E nel materiale di addestramento le stanze
  così — nessun vuoto dopo il suono diretto, coda corta, un microfono — erano il 5 %.
- **Il chorus del plug-in** non poteva suonare come un chorus ordinario: aggiunto il modo *Classic*. *Ensemble* resta identico al bit.

## 2026-12-31 — v0.7, terzo blocco: l'assistente che calcola

- **Richiesta del titolare:** prevedere migliaia di regolazioni sulla ripresa, poi poche scelte A/B per trovare il gusto; nessuna rete ([ASSISTANT.md](ASSISTANT.md)).
- La prima versione del punteggio sommava grandezze assolute, e la pratica vinceva sempre: tutte le voci ricevevano 1,60 s. In proporzione (logaritmi) la ripresa sposta la scelta.
- **La sorgente veniva riconosciuta male:** su 48 registrazioni di canto 3 erano «voce», e 37 note singole di strumenti su 48 lo erano. Quattro misure nuove, scelte guardando 192 registrazioni di tipo noto.
- Il confronto avviene allo stesso volume. La prima versione muoveva le manopole vere: una sessione salvata a metà confronto conteneva il candidato. Ora le manopole stanno ferme (`Audition`, ASSISTANT.md §5).
- Un test ha trovato un difetto vecchio della 0.5: col silenzio in ingresso il motore si riposa, e l'assistente restava in ascolto per sempre. Ora sente il silenzio e lo dice.

## 2026-12-31 — v0.7, tre revisioni indipendenti prima dell'addestramento

Tre revisori in sola lettura (coda, analisi, plug-in): **41 rilievi**, tutti controllati nel codice; 40 corretti, uno no. Per la coda e il chorus i test sono stati scritti prima e cadevano tutti e sette sul codice di allora; gli
altri sono nati con la correzione, e tre punti minori (costo dichiarato del disegno, anticipo a 176,4 e 192 kHz, larghezza quando la stanza non si sente mai da sola) non hanno un test proprio. I più istruttivi:

- **Coda.** *Density* abbassata con *Modulation* alta leggeva campioni non ancora scritti: crepitii a −7 dB. Un *Decay* cambiato nei 37 ms in cui i pesi si disegnano restava a metà per sempre (98 dB di errore a 1 s). Un *Freeze* già
  acceso all'avvio registrava i primi 60 ms e li teneva senza fine. Un *Freeze* più corto di 110 ms finiva con un gradino a −46 dB. Nessuno di questi appariva nei test a comandi casuali, che cercavano picchi e non *la cosa giusta*.
- **Analisi.** Una registrazione con la sola eco lasciava acceso il riverbero di serie; con la sola stanza, il chorus del preset. La somiglianza mostrata non lo diceva, perché la prova partiva da un plug-in vuoto. Ora una parte scelta
  diventa com'è sulla registrazione, anche quando non c'è, e una non scelta suona come prima. L'inverso di un'eco più forte del suono, o di un chorus al 100 %, cresceva senza fine. Un canale muto passava per stereo.
  Il silenzio digitale pesava più di tutto il resto.
- **Plug-in.** Il confronto dell'assistente muoveva le manopole vere: il candidato finiva nelle sessioni salvate, negli undo, nei preset.
- **Non corretto, con motivo:** l'inverso di chorus e flanger tratta il feedback come se tornasse subito, mentre nei nostri motori torna un campione dopo. Quello esatto è instabile sopra i 15 kHz quando miscela e feedback sommano più di uno;
  resta un −13 dB a 5 kHz solo nel caso peggiore (70 % e 50 %).
- **Lezione:** gli esami di un'analisi devono partire anche da uno stato che non è quello di serie, e contenere silenzi, tagli, un canale solo e valori ai limiti.
- **Riletta anche la correzione** da un quarto revisore: altri nove difetti, tre nati correggendo. Il peggiore: prendere una sala partendo da un preset con flanger spegneva il flanger, che in quei preset porta il suono diretto, e restava
  solo il riverbero. Uno era più vecchio: con un effetto trovato, i clic con cui si sceglie il modello passavano anche per quell'effetto. **Le correzioni si rileggono come il codice nuovo.**

## 2026-12-31 — v0.7, le registrazioni come sono davvero

- Le registrazioni di prova erano pulite, quelle degli utenti no. Le stesse 64, **sporcate** in cinque modi (fruscio e ronzio 50 e 38 dB sotto, MP3 a 128 kbit/s, tagli, banda stretta), hanno trovato in dieci minuti ciò che esami, test e quattro
  revisioni non avevano visto:
  - *fruscio a −50 dB*: negli acuti, nel decimo peggiore dei casi, un decadimento dodici volte troppo lungo. Il rumore era stimato una volta sola e per prudenza basso; il resto passava per una coda senza fine. Ora è un termine della legge;
  - *un buco di 0,7 s*: la rete giudicava asciutti i dieci secondi attorno, perché un suono che finisce di colpo sembra la prova che la stanza non c'è. Ora un taglio è per lei come il bordo del file. Il primo rimedio (riempire il buco col momento più
    quieto) non bastava; il secondo (ignorare ogni silenzio digitale) toglieva la prova migliore di una coda corta, quando il suono si era spento da solo. Vanno distinti;
  - MP3 e banda stretta: nessun danno.
- **La stessa sporcizia nel materiale di addestramento** ha fatto bene anche dove le registrazioni sono pulite: è varietà. Prove da 8 minuti, rimisurate con lo stesso esame: 1,107 com'era; 1,075 col rumore dei luoghi veri; 1,053 anche con un
  compressore e con voci e strumenti a velocità diverse; 1,045 col doppio di esempi nuovi.
- **Lezione:** prima di fidarsi di un esame, chiedersi quali registrazioni non contiene.
- **L'esame giusto dura due secondi.** Provare una rete nel plug-in costa minuti; darle direttamente 128 registrazioni in stanze misurate, sulla scheda, secondi. Ha mostrato subito un divario che l'esame sintetico nascondeva: 1,15 nelle stanze vere contro
  1,03 in quelle calcolate. Con un quarto di stanze misurate: 1,07, a parità di tempo, e solo un poco peggio in quelle calcolate (1,06).
- **Una trappola nelle stanze misurate:** «suono diretto» = i primi 2,5 ms sembra ovvio, ma in 2,5 ms i bassi non ci stanno, e a 125 Hz il riverbero risultava 10 dB più forte di quello che è. Lo stesso difetto stava nella verità dei nostri esami: sotto i
  450 Hz il livello in quelle stanze non è una misura.

