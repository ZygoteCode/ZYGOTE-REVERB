# ZYGOTE REVERB — Una coda più regolare del rumore: studio

26 dicembre 2026. **Solo carta**: nessun codice cambiato, nessuna prova eseguita (sul computer girava un training). Le misure citate sono quelle già
fatte per la v0.6.0. *Seguito: la proposta B è diventata il motore della v0.7, suonata dal vivo invece che come risposta fissa, e porta con sé D (note uguali) ed E (misure nuove):
[WEAVE_THEORY.md](WEAVE_THEORY.md).* Una revisione indipendente ha rifatto a mano i conti e controllato le fonti; le correzioni sono già nel testo.

- **[conto]** ricavato qui, a mano, con la formula scritta accanto; **[stima]** ordine di grandezza, da verificare;
- un numero fra parentesi quadre rimanda alle fonti in fondo. Note sulla percezione, in inglese:
  [`tail_perception_and_prior_art.md`](research/research_notes/Coda%20più%20regolare%20del%20rumore/tail_perception_and_prior_art.md).

"Nostro" vuol dire che non l'abbiamo trovato nelle ricerche fatte, non che nessuno l'abbia mai scritto. Rete, simboli e misure:
[RING_THEORY.md](RING_THEORY.md), [MEASUREMENTS.md](MEASUREMENTS.md).

## 1. In breve

Nella v0.6.0 la coda è uniforme in frequenza un po' più del rumore. In altre due misure, **livello nel tempo** e **ripetizione**, il totale è *pari* al rumore. Lì si vince o si perde
per colore e per fortuna, non per qualità (§2). Per staccarsi bisogna andare **molto sotto** il rumore, e una rete lineare lo può fare solo un poco.

| | Proposta | Migliora | Si sente? | Previsto | Costo | Rischio |
|---|---|---|---|---|---|---|
| **A** | **Prese bianche** (§5): la rete non legge più dentro i passa-tutto | la ripetizione | no, è già sotto la soglia | code piatte: da 0,031 a circa 0,02, il fondo del rumore | piccolo | basso |
| **B** | **Coda calcolata** (§6): una risposta all'impulso *costruita* regolare, non estratta a caso | tutte le misure, di molto | **possibile sui colpi**: un rumore dagli impulsi regolari suona leggermente più liscio di quello gaussiano [11] | a passi di 100 ms, ondeggiamento da un terzo a un decimo del rumore; quasi nessuna ripetizione | come una IR qualsiasi | basso: è ferma, non reagisce a niente |
| **C** | **Legge d'energia, livello** (§7): ogni banda segue l'energia che *dovrebbe* avere | il livello nel tempo della rete | non si sa: nessuna prova trovata | in somma sotto la metà del rumore; a un orecchio solo tre quarti | un sesto della rete **[stima]** | medio |
| **D** | **Legge d'energia, note** (§8): ogni nota tenuta riceve lo stesso riverbero | oggi, in ogni riverbero denso, due note vicine possono riceverne quantità molto diverse | **sì, in teoria più di tutte**; ma troppo regolare può suonare finto [13] | da 3,5 a circa 1–2 dB di differenza fra note | un filtro lento | medio |
| **E** | **Misure nuove** (§9) | la classifica non dipende più da colore e fortuna | – | – | nessuno | nessuno |

**Ordine consigliato: E, B, A, poi D. C solo se l'ascolto lo chiede.** B è anche l'esperimento più economico: in pochi minuti fa sentire se "più regolare del rumore" piace, prima di costruire altro.

B, C e D sono aggiunte: a quantità zero il suono della v0.6.0 resta **identico al bit**. A è un motore nuovo, con *Classic 0.6* accanto. L'intelligenza artificiale qui non serve: la risposta giusta si calcola. La stessa legge d'energia regge però le
idee con le reti ([NEURAL_STUDY.md](NEURAL_STUDY.md)).

## 2. Che cosa dicono davvero le due misure

### 2.1 Livello nel tempo: conta il colore

*Livello nel tempo* è quanto oscilla il livello, a passi di 20 ms, attorno alla retta del decadimento. Oscilla anche il rumore puro: in un passo ci sono pochi "grani" indipendenti, e tanti meno quanto più la coda è scura. Con `W_b` la larghezza in hertz
dell'ottava `b`, `T_b` il suo T60, `Δ` = 20 ms, due canali scorrelati:

    p_b(t) = 10^(−6t/T_b)

    σ(t) = 4,34 · √( Σ_b W_b p_b²  /  ( 2Δ (Σ_b W_b p_b)² ) )   dB

A questo si somma la curvatura: una coda i cui acuti muoiono prima non è una retta in dB, anche se è perfetta.

| Regolazione di fabbrica, senza modulazione **[conto]** | Rumore dello stesso colore | Curvatura | Insieme | Misurato (v0.6.0) |
|---|---|---|---|---|
| Hall, T30 2 s (T60 da 2,75 s a 125 Hz a 1,40 s a 8 kHz) | 0,35 dB | 0,17 dB | **0,39 dB** | 0,40–0,41 dB |
| Room, T30 1 s (da 1,41 a 0,71 s) | 0,35 dB | 0,17 dB | **0,39 dB** | 0,43–0,46 dB |
| la stessa *Hall* con decadimento uguale a tutte le frequenze | 0,15 dB | 0 | **0,15 dB** | 0,17–0,19 dB (rete da sola) |

L'ultima riga dice tutto: **a parità di qualità, una coda più chiara prende un voto più di due volte migliore.**

Ipotesi del conto: spettro piatto all'inizio, T60 costante dentro ogni ottava, 1,0 s nell'ottava dei 16 kHz, che non è misurata (senza quell'ottava le parti sono 0,36 e 0,15, il totale non cambia). Una misura sola, su 50 passi in *Hall* e 25 in *Room*,
sbaglia già del 10–14 %. Guardando ottava per ottava la v0.6 sta anzi un po' *sotto* il rumore fra 250 Hz e 1 kHz (del 17–23 %, [VALIDATION](VALIDATION.md) §10.3).

### 2.2 Ripetizione: siamo al fondo della misura

*Ripetizione a tono tolto* è la massima somiglianza della coda con sé stessa spostata di 2–100 ms. Anche il rumore, che non ripete niente, si somiglia un po' per caso. Con `T'_b` la durata efficace della banda nella finestra, `(∫p)²/∫p²`:

    σ_r² = Σ_b W_b / (2 T'_b)  /  (Σ_b W_b)² ,        massimo atteso su circa 1900 spostamenti: 3,6 σ_r

| | Fondo del rumore **[conto]** | Misurato, media di cinque decadimenti vicini |
|---|---|---|
| Hall, senza modulazione | 0,030 | 0,036 |
| Hall, modulazione di fabbrica | 0,030 | 0,030 |
| Room, senza / con modulazione | 0,042 | 0,042 / 0,043 |

Sopra il fondo c'è solo *Hall* da ferma. Con code piatte lo scarto è più chiaro (0,031 contro 0,017 a 2 s; 0,049 contro 0,024 a 1 s, [VALIDATION](VALIDATION.md) §10.1) e ha una causa probabile: §5.

### 2.3 Un solo lancio di dadi

Il confronto della v0.6 usa **una** resa per prodotto. La stessa regolazione, *Hall* con la modulazione di fabbrica, vale 0,044 in quella resa e 0,030 in media su cinque decadimenti distanti ±3 %. Differenze sotto 0,01 non dicono chi è migliore. Rimedio al §9.

## 3. Fin dove si può arrivare

*Questa parte serve a chi vuole controllare. Per le conclusioni bastano le frasi in grassetto; si può passare al §4.*

### 3.1 Il budget di quattro

Tolto il decadimento, sia `s(t)` la coda in una banda larga `B`, osservata per un tempo `T`, con energia 1. La funzione di ambiguità

    χ(τ, ν) = ∫ s(t) s*(t − τ) e^(−2πiνt) dt ,        M = |χ|²

mette tutto in un piano. `M` lungo `ν = 0` è la ripetizione a distanza `τ`; lungo `τ = 0` è l'ondeggiamento del livello a `ν` cicli al secondo; altrove, l'ondeggiamento delle singole bande. Nell'origine c'è il picco inevitabile, di volume `v₀ ≈ 1/(BT)`. Per il rumore, vicino
all'origine, `M` vale in media proprio `v₀`.

Due fatti noti [1, 2]: `M` ha volume 1, e la sua trasformata di Fourier bidimensionale è `M` stessa, ruotata di 90 gradi.

**Proposizione 1.** In una zona convessa e simmetrica attorno all'origine, di area `A`, la media di `M` fuori dal picco, **pesata verso il centro della zona**, non può scendere sotto `v₀ (1 − 4/A)`.

*Dimostrazione.* Sia `K` la zona rimpicciolita della metà (area `A/4`) e `φ`, il peso, la convoluzione di `K` con sé stessa: `φ` è massima nell'origine, dove vale `A/4`, è nulla fuori dalla zona e ha integrale `A²/16`; la sua trasformata `φ̂` è un quadrato, quindi mai negativa, e vale `A²/16`
nell'origine. Poiché `M` è la trasformata di sé stessa, `∫Mφ = ∫Mφ̂`. A destra tutto è positivo e il solo picco dà già `v₀ A²/16`. A sinistra il picco dà `v₀ A/4` e il resto è ciò che cerchiamo. Quindi il resto è almeno `v₀ (A/4)(A/4 − 1)`; diviso per `∫φ = A²/16` dà `v₀ (1 − 4/A)`. ∎

Vale quando la zona è molto più grande del picco e molto più piccola di `B × T`. Il caso limite, "una zona del tutto vuota non supera area 4", è la *clear area* di Price e Hofstetter (1965) [1]: ne abbiamo letto solo il riassunto; la dimostrazione qui è autonoma.

Tre conseguenze:

1. **Il rumore è già quasi il meglio possibile, se si pretende tutto.** Ciò che ondeggia fino a 25 Hz *e* ciò che si ripete fino a 100 ms, in ogni banda, è una zona di 50 Hz per 0,2 s: area 10. La media pesata può scendere al massimo del 40 % in potenza, 2,2 dB.
2. **Restano gli assi** (area quasi nulla) **e quattro unità d'area.** È un budget: va speso dove l'orecchio sente.
3. **Senza creare un ordine riconoscibile, circa due.** Per punti disposti nel piano, spegnere le irregolarità in una zona di area `A` consuma la frazione `A/2` delle libertà; finché ne resta qualcuna il disegno può essere disordinato, oltre diventa un cristallo [6]. Per una coda, cristallo vuol dire echi
   periodici.

### 3.2 Il limite in decibel

Guardando la coda come mappa di livelli nel tempo e nella frequenza, l'irregolarità è decisa **solo da dove cadono i buchi**, i punti in cui il livello va a zero: il livello in dB è il potenziale elettrico di cariche uguali poste nei buchi, uno per unità d'area (per il rumore sono studiati in [3]). Se i buchi stanno
su un reticolo, la varianza del logaritmo della potenza è

    Var = (1/π²) Σ 1/|ξ|⁴        somma sui punti ξ ≠ 0 dello stesso reticolo ruotato di 90 gradi

e fra i reticoli l'esagono è quello che la rende minima (Rankin, Cassels, Ennola, Diananda, Montgomery [5]). Per una finestra gaussiana **[conto]**:

| Coda | Dispersione |
|---|---|
| rumore | (10/ln 10)·π/√6 = **5,57 dB** |
| ZYGOTE v0.6.0 (finestra di Hann) | 5,2–5,5 dB |
| la più regolare senza un ordine riconoscibile **[stima]** | 3,8–4,3 dB |
| buchi in quadrato | 3,39 dB |
| **buchi in esagono: il minimo fra i reticoli** | 4,343 · √5,783 / π = **3,32 dB** |

(5,783 = 6 · 1,6449 · 0,7813 · 3/4: la somma per l'esagono di area 1.) L'esagono non è una coda usabile: serve a sapere dov'è il muro. Per il rapporto fra le potenze, invece del logaritmo, il minimo dell'esagono (1,1596 contro 2 del rumore) è stato esteso l'8 dicembre 2026 da reticoli a funzioni qualunque, in un preprint che
poggia su un'ipotesi non ancora dimostrata del tutto [4].

### 3.3 Piatta o densa: un riverbero fermo non può essere entrambe

Una nota tenuta riceve la potenza `|H(f)|²` della risposta alla sua frequenza. Se la coda è densa quel valore è casuale, e da una nota all'altra il livello varia con deviazione **5,57 dB** per canale (Schroeder 1954; misurato 5,1–5,6 dB in otto stanze [7]), 3,5 dB sommando due canali. Con più parziali uguali la deviazione per canale
scende: 3,5 dB con 2, 2,3 con 4, 1,6 con 8 **[conto]**.

Una risposta *esattamente* piatta esiste: è quella di un riverbero passa-tutto (Schlecht 2021 [8]). Ma ha un prezzo.

**Proposizione 2.** Un riverbero lineare e tempo-invariante, senza perdite fra `m` ingressi e `m` uscite, la cui energia decade in modo esponenziale con tempo T60, ha esattamente `m · T60 / 13,8` modi per hertz.

*Dimostrazione.* Per un passa-tutto il ritardo di gruppo medio è l'ordine `N` del filtro, cioè il numero dei suoi modi [9], ed è anche il baricentro nel tempo dell'energia della risposta, perché il modulo è 1 ovunque. Il baricentro di un esponenziale è `T60/13,8`. Quindi `N/fs = T60/13,8`. Con `m` canali lo stesso ragionamento vale per il
determinante della matrice di trasferimento, che è un passa-tutto di ordine `N`: il baricentro medio è `N/m`. ∎

Con T60 = 2 s e due canali: 0,29 modi per hertz, contro i 2,2 della nostra rete. Una coda così suona su modi isolati, cioè metallica. **O tutte le note uguali, o una coda densa.** Per avere le due cose il riverbero deve *reagire* a ciò che suona: è la proposta D.

## 4. Che cosa sente l'orecchio

| Irregolarità | Si sente? | Prova |
|---|---|---|
| **Grana veloce** (15–300 Hz) | **un poco** | il *velvet noise* (un impulso per ogni casella di tempo) è giudicato leggermente meno ruvido del rumore gaussiano da 2000 impulsi al secondo in su [11, 15]; di quanto, non è scritto nelle parti leggibili. Vale con suoni brevi, non con quelli continui [10] |
| **Ondeggiamento lento** (sotto 8 Hz) | forse, sotto 1 kHz | in media su 125 ms una banda dell'orecchio oscilla di 2,0 dB a 125 Hz, 1,1 a 1 kHz, 0,6 a 4 kHz **[conto]**. Su rumore continuo la soglia citata è circa 1 dB da picco a valle. Nessuna prova d'ascolto trovata |
| **Note tenute disuguali** | probabile | descritte da Schroeder e Logan nel 1961 e da Vickers nel 2006 [13, 19]. Nessuna prova controllata trovata |
| **Ripetizione al livello del rumore** | **no** | per colorare il suono serve un picco di 0,06–0,10 sotto i 25 ms [14]; fra 75 e 315 ms un picco di 0,20 prende ancora 88 su 100 [15]. Noi: 0,03–0,05 |

**E piace?** Nessuno studio trovato lo dimostra. C'è anche il parere contrario: una coda "liscia ma non troppo", perché un po' di fluttuazione serve a sembrare naturale [12]. Vickers fece seguire alla coda *esattamente* la legge del decadimento, con fasi inventate: le note tenute uscirono "artificialmente" lisce [13]. Per questo ogni proposta è
una **quantità**, e decide l'ascolto.

**Un vantaggio possibile, mai provato con un riverbero**: un rumore meno fluttuante copre meno la voce. In una prova con parlato elaborato, 7 dB sotto il rumore, togliere la fluttuazione al rumore porta l'intelligibilità da pessima a quasi perfetta [17]. Una coda regolare potrebbe lasciare le parole più chiare a pari livello.

## 5. Proposta A — Prese bianche

**La causa.** Ogni strato ha una linea e un passa-tutto; il 38 % circa delle prese (*Hall*, 50 %) legge la memoria del passa-tutto. Quella memoria contiene

    v[n] = t · Σ_k (−ρ)^k · y[n − kq]            ρ = ±g ,  t² = 1 − g²

cioè il suono e le sue repliche ogni `q` campioni: un pettine. La sua somiglianza con sé stessa a distanza `q` è `−ρ`. Le prese pesano il tempo che rappresentano, quindi una memoria lunga `q` porta la quota `q / (2·giro)` dell'energia:

    ripetizione alla distanza q  =  g · q / (2 · giro)

Con *Diffusion* 70 % (`g` = 0,59) e un giro di 1,10 s, sulle lunghezze nominali: 0,019 a 71 ms, **0,023 a 87 ms [conto]**, sempre alla stessa distanza. Sommata al caso è dell'ordine giusto per gli 0,031 misurati contro 0,017. Con decadimenti brevi la finestra di misura è più corta di un giro, vede meno strati, e la quota cresce:
fino a circa 0,06, quanto si misura in *Room* e *Plate* piccole. Da confermare con la prova 4. Le coppie di Golay non la tolgono: annullano ciò che due prese *diverse* hanno in comune, qui è una presa sola che si ripete.

**Il rimedio.** Leggere solo `y`, il segnale che entra nel passa-tutto, che è bianco, a età distribuite come il tempo che l'energia passa davvero nello strato:

    densità d'energia all'età u  =  1                      nella linea,  0 ≤ u < m
                                 =  (1 − g²) g^(2k)        nella memoria,  m + kq ≤ u < m + (k+1)q

L'energia esce allo stesso ritmo di oggi: l'integrale è `m + q`, e il decadimento resta esponenziale dal primo campione.

**I tre punti delicati**, tutti da provare:

1. *Golay resta esatto solo in parte.* La costruzione vuole pesi uguali e posti che siano somme di pochi ritardi, non posti qualunque. Due strade: posti *vicini* a quelli giusti, o un gruppo esatto per la linea e uno per ogni età della memoria. In entrambe la dispersione può perdere qualche centesimo di dB.
2. *Il tono delle prese.* La memoria della linea contiene il suono **prima** del filtro. Letta a età fino a 0,7–0,8 s chiede gruppi di tono più lunghi di quelli di oggi, pensati per 0,3 s. In alternativa si scrive in memoria anche `y`: una scrittura in più per linea.
3. *Contare due volte.* Un primo tentativo di leggere prima del passa-tutto, durante la v0.6, dava un livello più ondulato (0,25–0,30 dB invece di 0,17–0,19). La densità qui sopra corregge quel conto; resta da verificare che prese di strati vicini non cadano sullo stesso suono nello stesso istante.

**Che cosa aspettarsi.** Ripetizione al fondo del rumore a ogni colore. È pulizia, non un salto: sotto la soglia dell'orecchio eravamo già.

## 6. Proposta B — Coda calcolata

Una coda fatta di rumore è *un'estrazione*: ondeggia per caso. Una risposta all'impulso, invece, si può **costruire** in modo che non ondeggi, e poi suonare con la convoluzione che c'è già. È lineare e ferma: non reagisce al suono, non pompa, non distorce.

**Quanta libertà si consuma [conto].** Un segnale largo `W` ha `2W` numeri liberi al secondo per canale.

| Vincolo | Libertà usate |
|---|---|
| ogni banda dell'orecchio (larga `b`) tiene il livello piatto per variazioni fino a `b/4`: 33 Hz a 1 kHz, 114 Hz a 4 kHz | 25 % |
| nessuna ripetizione fino a 100 ms, in ogni mezzo secondo | 20 % |
| il livello dell'insieme piatto fino a 300 Hz | 1 % |
| **Insieme** | **46 %** |

Ne resta più di metà per suonare come rumore, senza ordine riconoscibile (area 0,9: sotto il 2 del §3.1).

**Perché anche le bande dell'orecchio.** Togliere la fluttuazione solo al segnale intero non basta: il filtro dell'orecchio può rimetterla [18]. Il *velvet noise*, che usiamo già per le IR sintetiche (4000 impulsi al secondo), è regolare nel totale e, negli acuti, anche nelle bande; nei bassi è di nuovo rumore qualunque.

**Come si costruisce**, fuori linea, in sottofondo, già con la larghezza stereo voluta (mescolare i canali dopo rovinerebbe la regolarità):

    parti da rumore, due canali con la correlazione voluta
    ripeti:   dividi in bande dell'orecchio; ogni banda diviso il proprio livello lento; somma
              dividi per il livello lento dell'insieme
              appiana lo spettro medio di ogni mezzo secondo, a celle di 5 Hz
    alla fine: decadimento T60(f) e pre-delay, come per le IR sintetiche di oggi

Il primo passo, su una banda sola, è il modo noto di fare *low-noise noise*; più bande insieme e il vincolo sulla ripetizione sono nostri.

**Previsto**, ondeggiamento rispetto al rumore dello stesso colore **[conto, ±0,05]**:

| Ottava | 125 | 250 | 500 | 1k | 2k | 4k Hz |
|---|---|---|---|---|---|---|
| passi di 20 ms | 0,74 | 0,68 | 0,55 | 0,36 | 0,30 | 0,21 |
| passi di 100 ms | 0,31 | 0,30 | 0,23 | 0,18 | 0,13 | 0,09 |

Il livello dell'insieme resta quasi solo la curvatura voluta. In ogni banda dell'orecchio sparisce il 44 % della potenza di fluttuazione, e con lei tutto l'ondeggiamento lento.

**Limiti.** Ferma: niente *Motion*, niente *Freeze* che evolve (resta il modo ibrido). Il vantaggio è sui suoni brevi: su un suono continuo le note si sommano e la coda torna a ondeggiare come rumore; per quello c'è D. Con due casse ogni orecchio sente la somma dei due canali, e metà della potenza di fluttuazione ritorna.

## 7. Proposta C — La legge d'energia: il livello

### 7.1 La legge

In una banda, l'energia *media* di infinite stanze con quel T60 non ondeggia. Obbedisce a un'equazione sola:

    dE_b/dt = − (13,8 / T_b) · E_b + G_b · |u_b(t)|²            u_b: ciò che entra nella rete, nella banda b

Una stanza vera, o una rete, è *una* estrazione attorno a quella media. L'idea è avvicinare la coda alla media con un guadagno lento e limitato, in quantità da 0 a 100 %.

Serve sapere che energia aspettarsi. Nell'anello della v0.6 si sa: esce a ritmo costante dal primo passaggio ed è proporzionale al T60 entro 0,2 dB ([RING_THEORY.md](RING_THEORY.md) §4.1). Quel numero è misurato sulla coda intera: va ricontrollato banda per banda. La legge costa un filtro del primo ordine per banda.

### 7.2 Senza latenza: l'errore torna indietro

Il regolatore somma nel tempo l'errore fra energia vera (i due canali insieme) ed energia attesa, e abbassa o alza il guadagno in proporzione. L'errore non sparisce: viene spostato verso oscillazioni più veloci, come fa il *noise shaping* dei convertitori. Se il regolatore lavora fino a `ν` hertz, su passi di durata `Δ` resta

    √( (1 − e^(−a)) / a ) ,   a = 2π ν Δ

**Regola [conto]**: un regolatore per ogni scala, dall'ottava alla banda dell'orecchio, ciascuno a un sedicesimo della larghezza della propria banda. Così lo sforzo è uguale ovunque (il guadagno si muove di circa 1,4 dB efficaci).

| Scala | Larghezza | Velocità | Resta, in somma dei canali |
|---|---|---|---|
| ottava a 500 Hz / 1 kHz / 2 kHz, passi di 20 ms | 354 / 707 / 1414 Hz | 22 / 44 / 88 Hz | 58 / 42 / 30 % |
| ottava a 250 Hz, passi di 20 / 100 ms | 177 Hz | 11 Hz | 73 / 38 % |
| banda dell'orecchio a 1 kHz, passi di 100 ms | 130 Hz | 8 Hz | 44 % |

**Vedere avanti senza latenza.** Una presa che legge a distanza `d` ha già in memoria ciò che suonerà nei prossimi `d` campioni. Leggendola 10 ms prima e ritardando il risultato di altrettanto, l'uscita non si sposta e il regolatore vede in anticipo l'86 % dell'energia (*Hall*, 50 %) **[conto]**. Con un guadagno mediato su 20 ms, a passi di 20 ms, resta il 49 %; senza
anticipo, con un guadagno che si muove altrettanto, il 66 %. È un miglioramento, non il punto di partenza.

### 7.3 Che cosa può andare storto

- **Un guadagno per canale toglie spazio.** Le differenze di livello fra le orecchie sono parte del senso di apertura: limitarle fa sembrare il suono meno esterno [16]. Quindi **un guadagno solo per i due canali**. Prezzo: a un orecchio solo resta circa il 77 % dell'ondeggiamento, non il 42.
- **Suoni intonati.** Due note vicine battono, ed è giusto così: un regolatore troppo veloce schiaccerebbe i battimenti. Sopra 10 Hz lavora solo se la coda è fatta di molti grani.
- **Shimmer** sposta energia da una banda all'altra: la legge va completata, o il regolatore si ferma.
- **Regali**: gli errori del decay EQ si riducono da soli, e *Freeze* resta davvero fermo.

## 8. Proposta D — La legge d'energia: le note

Stessa legge, risoluzione fine: celle di circa 10 Hz, variazioni più lente di 0,6 Hz (la stessa regola del sedicesimo). Per ogni parziale tenuto si confronta il riverbero che riceve con quello che dovrebbe ricevere.

    analisi:       finestre di 170 ms su ciò che entra e su ciò che esce
    correzione:    in dB, quantità × (atteso − vero), entro ±G; uguale per i due canali; smussata nel tempo e fra celle vicine
    applicazione:  un filtro a fase minima di 170 ms, rifatto ogni 50 ms in dissolvenza, col convolutore a latenza zero che c'è già

| Correzione | Differenza fra note pure, due canali insieme **[conto]** |
|---|---|
| nessuna (oggi) | 3,5 dB |
| piena, entro ±3 dB | 1,8 dB |
| metà, entro ±6 dB | 1,7 dB |
| piena, entro ±6 dB | 1,0 dB (il 9 % delle note arriva al limite) |

A un orecchio solo, con un guadagno comune, anche la correzione perfetta porta da 5,6 a 4,3 dB: il resto è differenza fra le orecchie, cioè spazio.

- **Quando si sente.** Suoni con pochi parziali e note lunghe: flauto, organo, voce a bocca chiusa, sintetizzatori, basso. Con molti parziali cambia il colore della nota più del suo livello.
- **Perché vale la pena.** Oggi le note che "saltano fuori" si curano con la modulazione, che in cambio le fa ondeggiare d'intonazione. Qui la nota resta ferma.
- **Il pericolo ha un nome**: regolarità finta (§4). La differenza con Vickers è che lì si *sostituiva* la coda, qui si corregge piano una coda vera. Quantità di partenza da provare: metà.
- Attacchi e note brevi non cambiano: la correzione non fa in tempo a formarsi.

## 9. Proposta E — Misurare senza sorteggio

1. **Rapporto col rumore dello stesso colore.** Per ogni coda si costruisce rumore con lo stesso decadimento in ogni banda e si dà il rapporto: 1,00 è come il rumore, 0,50 è la metà. Un prodotto più chiaro non è più avvantaggiato.
2. **Livello per ottava**, a passi di 20 e di 100 ms: niente curvatura, e si vede *dove* ondeggia.
3. **Almeno cinque rese davvero diverse** per prodotto. Spostare il solo decadimento non basta: nella v0.6 non cambia nessun ritardo, quindi le rese si somigliano. Va mossa di poco anche la dimensione. Errore scritto accanto; sotto due errori è pari.
4. **Ripetizione su code lunghe** (T60 da 6 a 10 s): la finestra si allunga e il caso scende con la radice della durata; ciò che non scende è ripetizione vera.
5. **Grana**: fluttuazione fra 15 e 300 Hz in bande dell'orecchio.
6. **Note tenute**: 73 quarti di tono da Do3 a Do6, puri e con 8 parziali; deviazione del livello del riverbero dopo 1,5 s, per canale e in somma.

Le misure vecchie restano nelle tabelle accanto alle nuove.

## 10. Prove da fare, in ordine, e quando fermarsi

Solo a computer libero e con il sì del proprietario. Nei giri della v0.6 si facevano 2–4 rese al secondo, quindi ogni prova sta in un paio di minuti **[stima]**. Soglie scritte ora, prima dei risultati, e ricavate dalle formule qui sopra.

| # | Prova | Si va avanti se |
|---|---|---|
| 1 | Formule del §2 contro rumore generato, media di molte estrazioni | scarto sotto il 10 %. Poi le code della v0.6, entro due errori di misura |
| 2 | **B**: una coda calcolata e una di rumore, stesso colore, fuori dal plug-in | entro 1,2 volte la tabella del §6 in ogni ottava; ripetizione ≤ 0,5 volte il rumore; dispersione non peggiore |
| 3 | **Orecchio del proprietario, alla cieca**: rumore, *velvet*, coda calcolata, e rumore corretto con la regola di C; rullante, voce, piano; cuffie e casse. Due domande separate: qual è più liscia, quale preferisci. Venti confronti per domanda | 15 su 20 (per caso succede 2 volte su 100). B entra se è preferita, o più liscia e non meno gradita. **C si fa solo se vince la sua coda**, non quella di B |
| 4 | **A**: prima si controlla che oggi i picchi cadano alle distanze `q` vere (non nominali); poi rete di prova, 40 semi, code piatte e di fabbrica | ripetizione ≤ 1,15 volte il rumore; dispersione e livello non peggiori di oggi |
| 5 | **D**: guadagni calcolati e applicati a rese già fatte, 73 note | entro 2,3 dB con ±3 dB di correzione (previsto 1,8) |
| 6 | Ascolto di D: flauto, organo, pad, basso, voce; quantità 0, 50, 100 % | preferita almeno a una quantità, 15 su 20 |
| 7 | **C**, solo se la 3 l'ha promossa | entro 1,2 volte la tabella del §7.2; primi 50 ms entro 0,5 dB; nessun click; nessun pompaggio su batteria |

**Nessuna regressione.** Quantità 0 = identico al bit, con il controllo di oggi (335 preset, 160 regolazioni casuali). Le IR sintetiche esistenti non cambiano: B è una famiglia in più. I guadagni di C e D stanno **fuori** dalla rete: la dimostrazione di stabilità (RING_THEORY §6) non cambia.

## 11. Che cosa è noto e che cosa è nostro

- **Noto**: funzione di ambiguità e suoi limiti; zeri della mappa del rumore; riverberi passa-tutto; i 5,57 dB; *low-noise noise*; *velvet noise*; *noise shaping*. Una coda che segue la legge *per costruzione* (Vickers 2006 [13]). I decodificatori AAC portano ogni banda di rumore alla sua energia esatta.
- **Nostro, per quanto ne sappiamo**: il budget d'area per decidere dove una coda può essere più regolare del rumore; il minimo di 3,32 dB; la densità modale obbligata di un riverbero passa-tutto; il pettine delle memorie e le prese per tempo di permanenza; la coda calcolata in bande dell'orecchio senza ripetizioni; una rete che resta la sorgente del
  suono e viene corretta verso la propria legge d'energia, con l'anticipo letto dalle proprie memorie.

## 12. Decisioni del proprietario

1. Quando il computer è libero: partono le prove 1–4? La 3 chiede circa venti minuti di ascolto.
2. Se la 3 va bene: B nella prossima versione, come nuova famiglia di spazi nel nodo di convoluzione?
3. D e C aspettano: prima le prove qui sopra e altre verifiche.

## Fonti

Letti direttamente salvo dove è scritto *riassunto*, *secondaria* o *risultato di ricerca*.

1. Price, Hofstetter 1965, limiti di volume e altezza della funzione di ambiguità (*riassunto*): https://scilit.com/publications/56a39600fbb8c4ea6ce319ecdf65fc93
2. Volume: https://en.wikipedia.org/wiki/Ambiguity_function . Autotrasformata (Siebert): nota di Woodward 1967 (*risultato di ricerca*), http://www.norbertwiener.umd.edu/crowds/documents/woodward1967.pdf
3. Bardenet, Flamant, Chainais, zeri dello spettrogramma del rumore bianco (*riassunto*): https://arxiv.org/abs/1708.00082
4. Cheng, 8 dicembre 2026, rapporto di Abrikosov, preprint: https://arxiv.org/abs/2612.12459
5. Minimo dell'esagono per le somme di Epstein (*riassunto*): https://arxiv.org/pdf/1504.01153 , https://arxiv.org/pdf/2611.06278
6. Configurazioni disordinate "stealthy hyperuniform", soglia χ = 1/2 (*riassunto*): https://arxiv.org/html/2504.10310v2 , https://arxiv.org/pdf/2304.09139
7. Schroeder 1954, 5,57 dB, e misure in otto stanze (*secondaria*): https://www.akutek.info/articles_files/stochastics_2.htm
8. Schlecht 2021, FDN passa-tutto (*riassunto*): https://arxiv.org/abs/2007.07337
9. J. O. Smith, ritardo medio di un passa-tutto (*risultato di ricerca*): https://ccrma.stanford.edu/~jos/pasp/Thiran_Allpass_Interpolators.html
10. Meyer-Kahlen, Schlecht, Lokki 2021. Attenzione: i suoi voti (0–100) confrontano rumori spezzati su 36 altoparlanti con un rumore gaussiano intero, che vale 100; non dimostrano che il *velvet* batta il rumore semplice:
    https://acris.aalto.fi/ws/portalfiles/portal/81259748/Perceptual_roughness_of_spatially_assigned_sparse_noise_for_rendering_reverberation.pdf
11. Välimäki, Lehtonen, Takanen 2013 (*riassunto*): https://doi.org/10.1109/TASL.2013.2255281
12. J. O. Smith, qualità desiderabili di una coda: https://ccrma.stanford.edu/~jos/pasp/Desired_Qualities_Late_Reverberation.html
13. Vickers, Wu, Krishnan, Sadanandam 2006: https://ccrma.stanford.edu/~larrywu/files/AES_121.pdf
14. Soglie di colorazione di Atal, Schroeder, Kuttruff e di Salomons, da Rubak 2004 (*secondaria*): https://www.akustinenseura.fi/wp-content/uploads/2013/08/o23.pdf
15. Välimäki, Prawda 2021, anelli di velvet noise (i valori dei picchi sono ricavati da noi): https://acris.aalto.fi/ws/portalfiles/portal/94807831/Late_Reverberation_Synthesis_Using_Interleaved_Velvet_Noise_Sequences.pdf
16. Catic e altri 2013, fluttuazioni fra le orecchie (*riassunto*): https://doi.org/10.1121/1.4812264
17. Stone e altri 2011 e 2012, maschere senza fluttuazione (*riassunto*): https://doi.org/10.1121/1.3641371 , https://doi.org/10.1121/1.4725766
18. Hilkhuysen, Macherey 2014 (*riassunto*): https://doi.org/10.1121/1.4890642
19. Schroeder, Logan 1961: https://hajim.rochester.edu/ece/sites/zduan/teaching/ece472/reading/Schroeder_1961.pdf
