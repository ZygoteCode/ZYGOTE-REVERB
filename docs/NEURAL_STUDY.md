# ZYGOTE REVERB — Dove l'intelligenza artificiale ha senso: studio

26 dicembre 2026. **Solo carta**: nessuna rete scritta o addestrata, nessuna prova eseguita, plug-in invariato. Una revisione indipendente ha rifatto i conti e controllato le fonti; le correzioni sono già nel testo.

- **[conto]** ricavato qui, a mano; **[stima]** da verificare;
- un numero fra parentesi quadre rimanda alle fonti in fondo. Note in inglese in
  [`research/research_notes/Intelligenza artificiale nel riverbero/`](research/research_notes/Intelligenza%20artificiale%20nel%20riverbero/);
- "nostro" vuol dire che non l'abbiamo trovato nelle ricerche fatte.

Lo studio sulla coda (nessuna rete, ma la stessa matematica) è in [EVEN_TAIL_STUDY.md](EVEN_TAIL_STUDY.md).

## 1. In breve

**La rete scrive la legge, il DSP la suona.** Nessuna rete tocca il suono diretto. Dice *quanto* di ogni suono deve entrare nel riverbero, o *quali istanti* di una registrazione rivelano la stanza. Il riverbero resta quello di oggi. Se la rete
sbaglia, sbaglia una quantità di riverbero: ciò che hai registrato resta com'è. Spenta, tutto è identico al bit.

| | Idea | Quando ascolta | Serve una rete? | Training | Verdetto |
|---|---|---|---|---|---|
| **1** | **Prendi lo spazio** (§4): suoni o trascini una registrazione, il riverbero prende *quella* stanza, con tutte le manopole vive | registrazione breve | minuscola, sopra una formula che abbiamo già | circa 10 minuti **[stima]** | **Sì, la più sicura.** Per dialogo e voce sola, non per canzoni intere |
| **2** | **Che cosa entra** (§5): stanza e rumore della voce non entrano nel riverbero; più avanti, fader su voce / batteria / resto di un mix finito | tempo reale | sì | **zero** per la voce sola: le reti sono già nostre. Circa 90 minuti per il mix **[stima]** | **Sì, la più originale.** Il mix per ultimo: mancano i dati |
| **3** | **Assistente che calcola, tu scegli** (§6): prevede migliaia di regolazioni sulla tua ripresa, scarta le sbagliate, poi poche scelte A/B trovano il tuo gusto | registrazione breve | **no** | nessuno | **Sì**: il metodo con le prove migliori |
| – | Coda più regolare del rumore | tempo reale o fuori linea | **no** | nessuno | Sì, studio a parte |
| – | Riverbero neurale, rete che sceglie le manopole, testo, foto, stanza stimata da una canzone (§7) | | | | **No** |

La risposta corta a "quanto senso ha": **reti in due posti precisi, e in uno dei due esistono già.** Tutto il resto lo fa meglio una formula. È lo stesso esito degli altri plug-in ZYGOTE: una rete serve dove l'informazione nel segnale non c'è o dove bisogna decidere; dove la risposta si
calcola, vince la matematica.

**Attenzione al nome.** In un sondaggio di novembre 2026 (2096 lettori) il 24 % chiude la pagina quando legge "AI"; il 49 % la accetta se fa un lavoro preciso [1]. Le funzioni vanno chiamate per ciò che fanno.

## 2. Dove oggi il plug-in indovina

| Funzione | Che cosa suppone | Limite |
|---|---|---|
| Assistente (v0.5) | cinque tipi di suono, riconosciuti con una decina di soglie scritte a mano; a ogni tipo una regolazione | non prova mai il risultato; non sa quanto riverbero *si sente* |
| Accordo a una IR | c'è un file di risposta all'impulso | quasi nessuno ce l'ha: ha una registrazione |
| De-esser e guardia dei transienti sulla mandata | forte e acuto = sibilante; salto di livello = attacco | non distinguono la voce dalla sua stanza, né il fiato dalle parole |
| Livello del wet | lo decide l'utente a orecchio | la stessa manopola dà quantità diverse su un rullante e su un pad |

## 3. Tre fatti che solo un riverbero ha

### 3.1 Il riverbero può aspettare

Una rete ha bisogno di vedere un po' avanti, e su un inserto quel tempo è latenza. Sulla **mandata** diventa pre-delay: il suono diretto non aspetta. Pre-delay di fabbrica: 20 ms.

| Finestra della rete | Attesa | Basta il pre-delay di fabbrica? |
|---|---|---|
| 256 campioni a 48 kHz | 5,3 ms | sì |
| 1024, senza sguardo in avanti | 21 ms | quasi: manca 1 ms |
| 1024, un passo avanti | 32 ms | no: serve alzarlo, o la parte iniziale entra tardi |

Vale quindi per voci, plate e hall. **Non vale per stanze piccole e ambienti**, dove il pre-delay è quasi zero.

### 3.2 Il riverbero fa la media

L'energia della coda in una banda è la somma pesata di ciò che è entrato, con memoria `T60/13,8`. Un errore casuale della rete, nuovo a ogni passo `τ`, arriva in uscita ridotto di

    √ tanh( 6,9 · τ / T60 )

| T60 | Errore casuale di 2,5 dB per banda, nuovo ogni 20 ms, diventa **[conto]** |
|---|---|
| 0,5 s | 1,3 dB |
| 1 s | 0,9 dB |
| 2 s | 0,7 dB |
| 4 s | 0,5 dB |

(Errori che durano di più si riducono di meno.) La prova pubblicata più vicina: un oggetto estratto da una separazione mediocre e **aggiunto alla registrazione intatta**, che è ciò che fa una mandata, resta accettabile fino a circa il suo livello naturale: 0 dB in media su nove
ascoltatori, da −7 a +13 secondo la persona [3]. Nessuno, che si sappia, l'ha provato con un riverbero in mezzo.

**Che cosa la media non nasconde**: ciò che entra per sbaglio *sempre*. Una batteria che trafila a −10 dB esce a −10 dB, solo più lunga. Le reti vanno quindi giudicate sul **trafilamento**, non sulla qualità del suono separato.

### 3.3 La perdita è già scritta

La coda della v0.6 segue una legge (energia proporzionale al T60 entro 0,2 dB, decadimento esponenziale dal primo campione):

    dE_b/dt = − (13,8 / T_b) · E_b + G_b · |u_b(t)|²

Quindi una rete che lavora per il riverbero si addestra **attraverso** la legge: si confronta l'energia della coda che ne esce con quella giusta, senza calcolare nessun riverbero e nessun audio. È un filtro del primo ordine per banda: quasi gratis, derivabile, e pesa gli errori come li peserà il
riverbero. Di più: poiché la coda è statisticamente rumore, si può **simulare** direttamente la sua energia con le fluttuazioni giuste (una distribuzione gamma di forma `W·Δ`, con `W` larghezza della banda e `Δ` durata del passo), invece di generare suono.

La stessa legge serve quattro volte: per addestrare (qui), per riconoscere una stanza (§4), per prevedere una regolazione (§6), per rendere regolare la coda ([EVEN_TAIL_STUDY.md](EVEN_TAIL_STUDY.md)).

## 4. Prendi lo spazio

### 4.1 Perché

Un solo prodotto, fra quelli trovati, trasformava una registrazione in **parametri** di un riverbero algoritmico, e solo per il dialogo: è fuori vendita e l'assistenza è finita il 24 settembre 2026. Gli altri restituiscono una risposta fissa o lavorano fuori linea. Noi abbiamo già metà del lavoro:
l'analisi che accorda il riverbero a una IR (v0.5), con T60 per banda, pre-delay, colore e pendenze.

Manca l'altra metà: sentire la stanza dentro una registrazione qualunque.

### 4.2 La formula, che c'è già

**Sparito il suono diretto, una registrazione non può spegnersi più in fretta della sua stanza.** Dalla legge, poiché ciò che entra non è mai negativo, per la parte riverberata e in media:

    − d ln E / dt  ≤  13,8 / T60          con uguaglianza solo quando la sorgente tace

Il primo salto, quando la voce tace, misura il rapporto fra diretto e stanza; ciò che segue misura il T60. Una nota che risuona da sola dà soltanto un limite ("la stanza è al più così lunga"). ZYGOTE REPAIR usa già questa legge per *togliere* il riverbero: un **banco di stanze**
`(T60, diretto/riverberato)` corre in parallelo, ognuna prevede l'energia dell'istante dopo, e chi prevede bene guadagna probabilità. Su 22 stanze da 0,2 a 1,65 s: errore medio 2 %, dispersione un fattore 1,3, correlazione 0,94. Nessuna rete.

### 4.3 La rete: un testimone, non un indovino

L'errore del banco viene da istanti che *sembrano* silenzio della sorgente e non lo sono: una vocale che sfuma, una corda che suona. Capirlo richiede di riconoscere i suoni: è il lavoro di una rete. Proposta nostra:

    ln P(stanza | tutto) = Σ_t  w(t) · ln p( energia al tempo t | stanza )  +  cost.          0 ≤ w(t) ≤ 1

La rete dà solo `w(t)`: **quanto quell'istante è un testimone credibile**. La stanza la calcola la formula.

- Con `w = 1` ovunque resta la formula sola: si parte da lì, non da zero.
- Il banco di REPAIR va prima adattato: la sua griglia si ferma a 2 s, e dimentica in pochi secondi perché segue una voce dal vivo. Qui serve arrivare a 10 s e ricordare tutta la registrazione.
- Non può inventare una stanza: se nessun istante è credibile, la probabilità resta piatta e il plug-in dice "non lo so".
- Bastano 10–20 mila pesi **[stima]**. In letteratura 8 737 pesi arrivano a un errore di 0,16 s su stanze mai sentite [4]; il guadagno veniva dai dati, non dalla grandezza.
- Le stanze lunghe non arrivano gratis: servono esempi da 0,2 a 10 s. La legge li genera senza calcolare audio.
- *Perdita*: `−ln P(stanza vera)`, attraverso il banco.

### 4.4 Quanto si può arrivare al massimo

Da un solo decadimento libero di durata `t`, in una banda larga `B`, una stima corretta in media che usa soltanto quella banda non può avere una deviazione più piccola di

    errore relativo sul T60  =  0,25 · T60 / √(B t³)

| | 125 Hz | 1 kHz |
|---|---|---|
| limite: una pausa, 20 dB visibili, T60 1 s **[conto]** | 14 % | 5 % |
| rete pubblicata più vicina: 2 milioni di pesi, guida una FDN a otto linee; errore mediano su 4 s di parlato [5] | 22 % | 11 % |
| differenza che si nota | 5 % per la norma ISO; 3–39 % in laboratorio secondo lo studio; 15–33 % col parlato in una scena realistica (quattro ascoltatori) | |

- Contano i **secondi di ascolto**, non la grandezza della rete: dieci pause valgono tre volte una.
- Il limite si calcola sulla registrazione dell'utente. **Il plug-in non mostrerà mai un'incertezza più piccola di quella possibile**, e segna "non misurata" la banda senza prove. Nessun prodotto trovato mostra quanto è sicuro.
- Un errore del 20 % sul T60 cambia la quantità di riverbero di 0,8 dB: si nota poco.

### 4.5 Dove non funziona, e la strada senza rete

- **Canzoni intere: no.** Sulla musica la sola prova recente con reti dà errori del 126–152 % sul T60 [6]; nel 2008 una rete più semplice stimava bene solo l'inizio del decadimento. Le note non si fermano, e i riverberi sono più d'uno.
- **Riverberi lunghi**: una pausa di 0,3 s in una sala di 1,8 s mostra solo 10 dB. Servono più pause o la fine del brano.
- **Hai anche la versione asciutta?** Allora non serve indovinare: dalle due versioni si calcola la risposta della stanza, e l'accordo a una IR di oggi fa il resto. **Zero training, precisione molto più alta.** Da fare per prima.

## 5. Che cosa entra nel riverbero

### 5.1 La regola

In ogni banda e istante la rete divide la potenza in parti che sommano a 1: `p_1 + p_2 + … = 1`. Ogni parte ha un fader `w_k`. La mandata è l'ingresso con il guadagno

    G² = Σ_k w_k² · p_k

- Tutti i fader a 1: `G = 1`, **identico a oggi**.
- L'energia che entra è quella giusta anche se la rete è incerta, purché sia giusta in media: e il riverbero sente soprattutto le medie (§3.2).
- L'errore cresce con la *differenza* fra i fader: "12 dB in meno" è molto più sicuro di "togli".

Il diretto non passa mai dalla rete.

**Perdita** per addestrarla, nostra. A ogni esempio si estraggono a caso fader e T60, e si confrontano le energie della *coda*, non i suoni separati:

    L = Σ_b,t  E ln(E/Ê) − E + Ê            E, Ê: energia della coda (§3.3) con le quote vere e con quelle stimate

- `Ê` dipende dalle quote in modo lineare, quindi `L` è convessa nelle quote: la perdita non aggiunge minimi falsi.
- La risposta che costa meno è la *media* di ciò che è possibile, ed è la media che il riverbero sente.
- Gli errori veloci, che il riverbero cancella, pesano poco; il trafilamento, che resta, pesa tutto.
- Tre accorgimenti: un pavimento sotto `Ê`; peso uguale a ogni banda e a ogni esempio, altrimenti decidono solo i momenti forti; in tempo reale la rete può rimediare dopo a un errore di prima, quindi la media è giusta per la coda, non per forza per il singolo istante.

### 5.2 Voce sola: le reti ci sono già

ZYGOTE REPAIR ha due reti dal vivo addestrate, provate e pubblicate, con attesa di 5,3 ms, motore C++ senza librerie esterne e licenza AGPL, dello stesso titolare: una toglie il rumore (0,76 milioni di pesi), una la stanza (0,90). Messe sulla **mandata** e non sul suono diretto:

- una voce registrata in camera entra asciutta nel plate: **una stanza sola invece di due sovrapposte**;
- fruscio, ventola e rientri delle cuffie non diventano una nuvola continua;
- i difetti di una rete dal vivo restano dietro il riverbero, e la voce diretta non cambia.

Costo: circa 1,4 miliardi di moltiplicazioni al secondo ciascuna; CPU non misurata. **Solo voce**: queste reti trattano gli strumenti come rumore. Per gli strumenti esiste una rete per la stanza, con 32 ms di attesa e un guadagno piccolo.

**Dal vivo e a qualità massima.** Dal vivo le reti da 5,3 ms. In esportazione, o con un pre-delay lungo, le versioni *Studio* della stessa famiglia (85 ms), che tolgono di più.

**Nessun training per sapere se vale.** È la prova più economica di tutto lo studio. Su una registrazione già asciutta non farà niente, ed è giusto così.

### 5.3 Mix finito: voce, batteria, resto

Riverbero solo sulla voce di una base già chiusa, o solo sul rullante di un loop. Esiste nei programmi per DJ; in un riverbero da studio non l'abbiamo trovato. Una rete da 131 mila pesi separa in tempo reale con 4,7 dB su un processore audio da 1 GHz, con 46 ms di attesa [7].

Tre ostacoli, in ordine di peso:

1. **Dati.** Batteria e strumenti con licenza libera abbondano. Mancano voci pop prodotte: circa 16 ore fra VocalSet, URSing e LM-SSD, in gran parte esercizi o voci grezze. Addestrare solo su musica sintetica è una trappola provata: 6,2 dB sul sintetico, 0,3 su registrazioni vere [8]. Le raccolte standard sono non
   commerciali e non vanno d'accordo con una licenza AGPL. **La fonte migliore sarebbero tracce separate di cui il proprietario ha i diritti.**
2. **Altre verifiche** prima di pubblicarla. Dividere per *struttura* (note, attacchi, fiato, stanza, rumore) invece che per strumento è una strada diversa, da provare per prima.
3. **Richiesta.** Nessun utente trovato che la chieda: la domanda è supposta.

La rete sarebbe la stessa proposta nello studio di ZYGOTE EQ per un fader su una sola sorgente: un training solo potrebbe servire a due plug-in.

## 6. Un assistente che calcola, e tu scegli

### 6.1 Prevedere senza suonare

Oggi l'assistente riconosce il tipo di suono e applica una ricetta. Con la legge d'energia può **calcolare** che cosa succede: dagli 8 secondi ascoltati si ricavano, per ogni regolazione, i livelli della coda in ogni banda e istante, con un filtro del primo ordine. Dieci bande per 800 istanti per diecimila
regolazioni sono 80 milioni di moltiplicazioni: una frazione di secondo **[conto]**. Nessun assistente trovato dichiara di provare le regolazioni prima di proporle.

Che cosa può dire con prove alle spalle:

- **Troppo o troppo poco.** Da 80 mix giudicati da 34 persone formate esiste una regola pubblicata [9]: con il riverbero a −9 LU o più rispetto al resto (LU: unità di loudness, grande come un dB), *ogni* mix è stato giudicato troppo bagnato; attorno a −14 LU è la zona buona, un po' meno con decadimenti
  lunghi. Vale per il riverbero di un mix intero: su una traccia sola è un'indicazione.
- **Quantità.** La differenza di loudness fra wet e dry predice quanto riverbero si sente quasi quanto il modello migliore (correlazione 0,83 contro 0,85 [10]). Una manopola tarata così vorrebbe dire la stessa cosa su un rullante e su un pad.

Che cosa **non** può dire: quale riverbero piacerà. Non abbiamo trovato nessuna prova d'ascolto in cui impostazioni automatiche di riverbero battano un preset, una regola o un fonico. Un giudice neurale generico, sul riverbero, vale quanto il caso (52 % contro 49 % [11]).

### 6.2 Allora sceglie chi ascolta

L'assistente tiene le 5–7 regolazioni dentro la zona giusta e diverse fra loro, a pari loudness. Poi chiede: "A o B, e di quanto?".

- **Prova migliore trovata**: 20 persone, tre parametri di un apparecchio acustico, 20 confronti: la musica sale da 60,0 a 66,5 su 100 sopra l'impostazione automatica; 2 su 20 peggiorano [12]. Non è un riverbero: uno studio così sui riverberi non l'abbiamo trovato.
- **Quanto portano dieci risposte [conto]**: con semplici A/B non più di 29 regolazioni distinguibili; dire anche "di quanto" porta di più. In pratica due o tre assi: *quanto*, *quanto lungo*, *quanto chiaro*. Non tutte le manopole.
- Regole che vengono dalle prove: la regolazione di partenza resta sempre fra le scelte; non si finisce mai su qualcosa di peggio; si può smettere quando si vuole; il gusto resta sul computer dell'utente.

Matematica: una curva di gradimento con la sua incertezza (un processo gaussiano) su tre numeri, aggiornata a ogni risposta. **Nessuna rete, nessun training.** Usato dal proprietario su dieci riprese, darebbe anche valori di fabbrica decisi da un orecchio.

## 7. Dove non metterla

| Idea | Perché no |
|---|---|
| Riverbero generato da una rete | la coda è già al livello del rumore; per superarlo basta una formula. Una rete toglierebbe manopole, automazione e CPU |
| Rete che sceglie le manopole dal suono | nessuna prova trovata che batta un preset; nessuna raccolta trovata con traccia asciutta, riverbero scelto e voto; e per il riverbero non c'è *una* risposta giusta, ma una zona |
| Rete al posto delle soglie che riconoscono il tipo di suono | almeno cinque prodotti ascoltano una volta e propongono: sarebbe uno in più. Costa meno mostrare "ho sentito una voce: giusto?" e lasciare correggere |
| "Rendila più calda" a parole | senza esempi i modelli linguistici vanno da 0,45 a 0,70 contro 0,75 del caso (più basso è meglio), con esempi 0,27; nessuno ha ascoltato il risultato [13]. Due prodotti lo vendono già |
| Stanza da una foto | spettacolo, non qualità |
| Stimare il riverbero già presente nella musica per compensarlo | errore di 5–6 dB su una zona larga 4,5 [6, 9]: tirare a caso. Sulla voce basta un avviso: "è già bagnata" |
| Smascheramento continuo fra tracce | esiste già in più prodotti, e basta una formula |
| Lancio automatico di fine frase | c'è in tre plug-in, uno uscito questo mese; basta riconoscere la pausa. Semmai una comodità, senza rete |
| Rete che impara mentre si usa | la stessa sessione suonerebbe diversa domani |

## 8. Dati

Per *Prendi lo spazio* c'è già quasi tutto su questo computer, raccolto per gli altri plug-in:

| Serve | C'è | Licenza | Manca |
|---|---|---|---|
| Voci asciutte | VCTK, TSP, AVID, VocalSet, URSing | CC BY 4.0, tipo BSD | – |
| Strumenti asciutti | GuitarSet, TinySOL, clip di FSD50K e ARCA23K | CC BY 4.0, CC0, CC BY 3.0 | batteria vera, basso, tastiere |
| Stanze misurate | 370 risposte di otto raccolte | CC BY 4.0, MIT | **sale lunghe** (la copia pronta è tagliata a 1,4 s). Libere: BUT ReverbDB, Multi-Room Transition, Detmold |
| Riverberi artificiali | il nostro motore: quanti se ne vuole, con la verità nota | nostra | – |
| Esame | ACE (sette stanze misurate per una gara di stima), mai usato per addestrare | CC BY 4.0 | registrazioni vere del proprietario in stanze sue |

Da non usare nei pesi: MUSDB18, MoisesDB, MedleyDB, EARS, MAESTRO, OpenAIR (da controllare spazio per spazio), EchoThief e MIT IR Survey (nessuna licenza utilizzabile trovata).

## 9. Un training veloce sulla RTX 2060

**Che cosa lo rende veloce**, in ordine di importanza:

1. **Niente audio.** Le voci asciutte diventano una volta sola energie per banda e restano nella memoria della scheda (18 ore in 2 GB, misurato in DEESS). Stanza, coda, livello e rumore sono operazioni su quei numeri: la stanza è il filtro del primo ordine del §3.3 più la fluttuazione giusta.
2. **Si parte dalla formula**, non da zero: la rete impara solo i pesi dei testimoni, o solo la correzione.
3. **Reti minuscole**, e la memoria lunga affidata al banco di stanze, che è matematica esatta e non deriva.
4. **Minuti fissati prima**, tasso che scende a zero alla fine, media dei pesi, due corse dalla stessa partenza: ricette già provate negli altri plug-in.

Dagli ottimizzatori nuovi ci si aspetta 1,1–1,4 volte, non dieci. La velocità vera viene dai punti 1 e 2.

| Rete | Base del conto | Pilota | Definitivo **[stima]** |
|---|---|---|---|
| Prendi lo spazio, 10–20 mila pesi | DEESS: 286 mila pesi, 0,11 s a passo, 12,2 minuti | 3 min | **8–10 min**, più 5 di controlli |
| Che cosa entra, voce sola | reti di REPAIR già addestrate | 0 | **0** |
| Che cosa entra, mix finito, 130–250 mila pesi | GATE: 230 mila pesi, 0,35 s a passo per 64 s di suono, 90 minuti previsti; REPAIR dal vivo: 80 | 8 min | **60–90 min** |

I minuti esatti si dicono dopo aver misurato un passo a scheda libera, e **nessun training parte senza ordine del proprietario**.

## 10. Errori da escludere prima, non dopo

Quasi tutti già pagati in un altro plug-in ZYGOTE.

| Errore | Prova prima di partire |
|---|---|
| Si addestra dove la formula è già al massimo (TUNE, tre piloti persi) | tetto con risposte perfette (§11, passo 1); sotto soglia non si comincia |
| Voci "asciutte" con dentro una stanza (REPAIR) | solo voci che si spengono ad almeno 320 dB al secondo |
| La risposta nascosta nella domanda: fruscio, fondo, taglio dei bassi che cambiano con la stanza (COMP, visto sulla carta) | una regressione che riceve solo il fondo non deve indovinare niente |
| Stessa stanza o stessa persona da due parti (GATE, TUNE) | divisione per stanza, persona e raccolta |
| Stanze calcolate troppo ricche di bassi (REPAIR, +9,5 dB) | esame solo su stanze vere |
| Esame troppo facile, con poche code lunghe (molti lavori pubblicati) | un gruppo d'esame da 2 a 6 s |
| Provata a spezzoni, usata di continuo (REPAIR) | mezz'ora di fila, stesso risultato |
| Silenzio digitale, 44,1 e 96 kHz, mono, file compressi (DEESS, GATE, REPAIR) | tabella delle condizioni |
| Un voto ingannabile (GATE) | rete finta che sa la verità, rete muta, rete in ritardo: la prima deve vincere |
| C++ diverso dal laboratorio (TUNE, DEESS) | rete non addestrata già nel plug-in, uguale entro 0,00003 |
| I numeri dicono sì, l'orecchio no | ascolto del **pilota**, prima del definitivo |

## 11. Piano e cancelli

Soglie scritte ora, prima dei risultati. I passi 0–2 non usano la scheda video; partono solo a computer libero.

| Passo | Che cosa | Durata **[stima]** | Si va avanti se |
|---|---|---|---|
| 0 | Questo studio | fatto | la direzione piace |
| 1a | **Voce sola**: reti di REPAIR sulla mandata; dieci voci registrate in stanze vere e cinque già asciutte; venti confronti alla cieca | 10 min + ascolto | preferita 15 volte su 20; la parola nella coda non perde più di 1 dB fra 1 e 4 kHz; sulle voci asciutte la coda cambia meno di 0,5 dB |
| 1b | **Banco di stanze** con la griglia allungata a 10 s, senza rete, su ACE e su code nostre da 0,3 a 6 s | 10 min | si sa quanto resta da guadagnare: se l'errore **mediano** è già sotto il 12 % da 500 Hz in su, **la rete non si fa** |
| 1c | Lo stesso, con i testimoni veri (si sa quando la sorgente tace) | 5 min | è il tetto della rete: deve almeno dimezzare l'errore mediano |
| 1d | Dalle due versioni, asciutta e bagnata, alla stanza | 5 min | T60 entro il 5 % |
| 1e | **Mix**: quote vere di voce / batteria / resto in 31 bande, su estratti usati solo per misurare | 10 min | trafilamento sotto −12 dB, altrimenti non si comincia |
| 2 | Assistente: la legge contro il riverbero vero, 50 regolazioni su cinque riprese, ottava per ottava | 5 min | livello previsto entro 1 dB |
| 3 | Pilota di *Prendi lo spazio*, su ordine | 3 min di scheda | copre almeno metà della strada fra 1b e 1c, anche su stanze mai viste |
| 4 | Ascolto: tre registrazioni vere, la stanza presa contro quella regolata a mano | 10 min | non peggio di una regolazione fatta a mano in due minuti |
| 5 | Training definitivo, **su ordine**, minuti esatti detti prima | §9 | – |

**Ogni pilota si misura in tre modi**, sulle stesse prove: la formula da sola, la rete da sola (senza banco), le due insieme. Se insieme non vincono, la struttura del §4.3 è sbagliata e si vede subito.

**Regola**: se la formula basta, la rete non si fa. In TUNE quasi tutto il guadagno veniva dalla matematica esatta; può succedere anche qui, e sarebbe la notizia migliore.

**Come entrerebbe nel plug-in**: tutto facoltativo e spento di serie; niente calcolo quando è spento; il risultato di *Prendi lo spazio* e dell'assistente finisce nelle **manopole normali**, si modifica e si annulla; il numero di versione della rete sta nella sessione, così i lavori vecchi non cambiano.

**La promessa pubblica.** Oggi [ASSISTANT.md](ASSISTANT.md) dice "nessuna rete neurale" e [SMART.md](SMART.md) "nessuna AI". Se si va avanti le frasi cambiano, e le cambia il proprietario.

## 12. Che cosa può smentire questo studio

- Il banco di stanze può essere già abbastanza buono: allora *Prendi lo spazio* esce senza rete.
- Togliere la stanza dalla mandata può non sentirsi, se la voce era già discreta (passo 1a).
- La prova sugli oggetti estratti [3] ha nove ascoltatori e usa parlato, senza riverbero in mezzo.
- Il vantaggio della media (§3.2) vale per la coda, non per le prime riflessioni.
- Nessuna affermazione di superiorità sui concorrenti è possibile prima di misure e ascolti.

## 13. Decisioni del proprietario

1. Quando il computer è libero: partono le prove 1a–1e e 2? Nessuna rete si addestra.
2. **Ordine consigliato**: voce sola sulla mandata (reti già nostre), stanza dalle due versioni, assistente che calcola. Poi, se 1b e 1c lo dicono, la rete di *Prendi lo spazio*. Il mix finito per ultimo.
3. Mix finito: solo dati con licenza libera e tracce tue, o la funzione aspetta?
4. Cinque registrazioni tue in stanze diverse, e cinque asciutte: sono l'esame più vicino all'uso vero.
5. Si può copiare in REVERB il motore delle reti di REPAIR, con i due file di pesi e le attribuzioni dei dati?

## Fonti

**(r)** pagina o testo letti; le altre da riassunti o risultati di ricerca, da ricontrollare prima di citarle altrove.

1. Bedroom Producers Blog, sondaggio del 9 novembre 2026 **(r)**: https://bedroomproducersblog.com/2026/11/09/bpb-reader-poll-ai/
2. Come il riverbero smorza le modulazioni, in Unoki e altri 2013 **(r)**: https://www.eurasip.org/Proceedings/Eusipco/Eusipco2013/papers/1569746153.pdf
3. Coleman e altri 2018, oggetti estratti aggiunti all'originale **(r)**: https://personalpages.surrey.ac.uk/p.jackson/pub/lva18/ColemanLiuFrancombeJackson_14LVAICA2018_preprint.pdf . Sul remix: Wierstorf e altri 2017 **(r)**:
   https://hagenw.github.io/pubs/wierstorf_et_al-2017-evaluation_of_source_separation_for_remixing.pdf
4. Bryan 2020, stima di T60 e DRR con 8 737 pesi **(r)**: https://ar5iv.labs.arxiv.org/html/1909.03642
5. Götz e altri 2025, FDN guidata da una rete; errori letti da una figura **(r)**: note [`blind_matching_estimation.md`](research/research_notes/Intelligenza%20artificiale%20nel%20riverbero/blind_matching_estimation.md) §1.2 e §2
6. Callens, Cernak 2020, parlato e musica **(r)**: https://ar5iv.labs.arxiv.org/html/2010.11167 . Kendrick e altri 2008 (riassunto): https://doi.org/10.1121/1.2931960
7. Separazione su un processore audio, settembre 2026 **(r)**: https://arxiv.org/html/2609.12201v1
8. Divario fra sintetico e vero, 2025 **(r)**: https://arxiv.org/html/2505.17823v1
9. De Man, McNally, Reiss 2017 **(r)**: http://www.brechtdeman.com/publications/pdf/jaes-DREAMS-hires.pdf
10. Uhle, Paulus, Herre: modelli della quantità di riverbero percepita, 14 professionisti per prova **(r)**: note [`mix_aware_and_preference.md`](research/research_notes/Intelligenza%20artificiale%20nel%20riverbero/mix_aware_and_preference.md) §3
11. Text2FX 2025: https://arxiv.org/html/2409.18847v2
12. Jensen e altri 2019 **(r)**: https://doi.org/10.1177/2331216519847413
13. LLM2Fx 2025: https://arxiv.org/html/2505.20770v2
