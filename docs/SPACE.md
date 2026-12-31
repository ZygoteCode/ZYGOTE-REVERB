# ZYGOTE REVERB — Prendi lo spazio (v0.7)

Codice: `Source/DSP/Analysis/Space/` (senza JUCE), `Source/DSP/Analysis/Rehearsal.*`, `Source/Plugin/SpaceTaker.*`, `Source/GUI/SpacePanel.*`.
Riga di comando: `zygote_reverb_space`. Rete: `Research/Python/space/`. Test: i casi `[space]` di `SpaceTests.cpp` e di `AssistantTests.cpp`.
Che cosa esisteva già è in
[research/research_notes/Prendere lo spazio da una registrazione](research/research_notes/Prendere%20lo%20spazio%20da%20una%20registrazione/).

## 1. Il problema

Si trascina una registrazione — una voce, uno strumento, un brano — e il plug-in deve suonare nello stesso spazio, **con le proprie manopole**, non
con una risposta all'impulso congelata. Della registrazione non si conosce l'originale asciutto. Si cerca, nell'ordine in cui le cose si possono
togliere una dall'altra:

1. un delay o un ping-pong (tempi, livello, feedback, filtri, larghezza);
2. un chorus o un flanger (velocità, profondità, centro, fase fra i lati, miscela, feedback);
3. la stanza: decadimento e livello per ottava, istante d'arrivo, larghezza;

e l'utente sceglie che cosa prendere: spazio, coda, tono, larghezza, livello, delay, modulazione.

Tutto lavora a 48 kHz, su un filo in sottofondo, sui 30 secondi del file in cui i suoni muoiono di più: lo spazio si sente lì. Un solo suono a due livelli — un file mono, anche
spostato di lato, con un canale muto o rovesciato — conta come mono: non ha lati da ascoltare.

## 2. La spiegazione giusta lascia il suono più semplice

Un effetto aggiunge copie. Se si indovina quale, e lo si toglie esattamente, resta la sorgente; se si sbaglia, si aggiungono altre copie. Serve una
misura di quanto un suono sia complicato.

Sia la sorgente un segnale il cui livello cambia da momento a momento e da banda a banda, `X(t, f) ~ CN (0, s²(t, f))`, con `s²` ignoto. Messa in `s²`
la sua stima migliore — l'energia media nelle vicinanze — la verosimiglianza diventa, a meno di costanti,

    J = media ln E(t, f) ,     E(t, f) = media locale di |X|² .                                         (1)

Il minimo di `J` è la spiegazione più probabile. Un pettine riempie i vuoti fra i suoni, e il logaritmo guarda soprattutto i vuoti: `J` sale. «Locale»
vuol dire più largo dei denti del pettine cercato. Con due canali al posto di `E` c'è il determinante della loro covarianza locale 2×2,

    J = media ln det C(t, f) ,                                                                          (2)

che scende anche quando i canali si rivelano lo stesso suono (una sorgente al centro, un effetto stereo). L'inverso di un filtro monico a fase minima
ha `media ln |H|² = 0`: i confronti fra spiegazioni diverse sono leali senza altri termini.

## 3. Delay e ping-pong (`EchoFinder`)

**Candidati.** I canali, sbiancati banda per banda, si correlano col proprio passato fino a 2 s, mezzo secondo alla volta. Ogni pezzo si misura in unità del
proprio rumore e si limita a ±4: un ritardo deve valere quasi sempre. Due note simili non bastano. La quota di pezzi in cui vale è la *costanza*.

**Prova.** Il nostro delay ha la forma `Y = X (1 + m z / (1 − G z))`, `G = g F(f)`, `F` i filtri dell'anello, `z` il ritardo. L'inverso è esatto:

    X = Y (1 − G z) / (1 + (m − G) z) .                                                                 (3)

Per ogni candidato si cercano `m`, `g` e i filtri che rendono minimo (2); per il ping-pong anche la larghezza e il lato che comincia. Il ritardo si affina
dalla pendenza della fase, ben sotto il campione. Un'eco si accetta se il suono diventa più semplice di almeno 0,01 e la costanza supera 0,72 (sotto i 70 ms:
0,12 e 0,93, perché la prima riflessione di un muro è fatta allo stesso modo).

**Che cosa non è un'eco.** Una drum machine, un loop, una nota tenuta si ripetono senza fine: come eco vorrebbero un feedback vicino a 1. Oltre 0,92, o se le ripetizioni durassero più di 45 s, si rifiuta (con un fruscio sopra, una drum machine sembra un'eco di 1,3 s con feedback 0,9: morirebbe in 83 s). E un ritmo spiega
la registrazione altrettanto bene *a rovescio*: si rifà la prova sul nastro girato, e se guadagna più dell'80 % di quella diritta non è un'eco (la freccia del tempo, §5.3): le eco vere guadagnano fra 0 e il 35 %
(70 % in una sala lunga), un ritmo dal 90 al 110 %.

**L'eco e la stanza: in fila o affiancate?** Se le ripetizioni passano anch'esse per la stanza, `y = (1 + mE)(x + Rx)`; se le due stanno fianco a fianco, come due mandate, `y = x + mEx + Rx`.

*Il centro da solo.* Affiancate, l'eco ripete soltanto il suono asciutto, che sta al centro, e niente di ciò che la stanza mette ai lati. Allora la (3) va applicata al centro, non ai due canali:

    X = Y − m z / (1 + (m − G) z) · (Y_sinistra + Y_destra) / 2 .                                       (3b)

Le due forme si provano tutte e due. Fianco a fianco la (3b) lascia un suono da 1,2 a 2,7 volte più semplice; in fila succede il contrario (24 casi su 24 e 7 su 8 sulle prove). Così si riconosce il
collegamento, e il livello non è più quello di un compromesso: l'errore tipico scende da 1,8 a 0,7 dB.

*Che cosa resta alla stanza.* Dopo la (3) la stanza affiancata ha ripetizioni **sue**, rovesciate, e una coda che sembra doppia. Ma l'inverso è nostro: si conosce la serie `Σ w_k z^k`, e per un suono diffuso le copie di età
diversa sono estranee, quindi si sommano le energie `|w_k|²` — dopo aver sommato, come ampiezze, tutto ciò che arriva alla stessa età (nel ping-pong due strade interferiscono: sommarne le energie dava una coda
di 0,4 s per una di 1,9). `energyThroughInverse` entra nella (5) al posto di `s`.

*Se è in fila.* La stanza risponde anche alle ripetizioni. Se sta ferma, la (3) toglie anche quelle risposte. Se si muove — quasi tutti i riverberi hanno una modulazione — ciò che ha fatto di una ripetizione non è una
ripetizione di ciò che ha fatto del suono: gli acuti restano, i bassi no. Perciò nella (5) la stanza risponde a `s + κ · ripetizioni (s)`, con `κ` libero fra 0 e 2 per ogni ottava.

*Il livello vero.* Accanto a una stanza forte l'eco si sente più bassa di com'è, perché il passato contro cui si misura contiene anche la stanza: è la regressione contro un segnale con del rumore sopra, che viene sempre corta. Di
quanto, lo si chiede alla registrazione: vi si mette dentro un'eco **nota**, a un altro ritardo, e la si misura allo stesso modo (`trueLevel`). Su 58 registrazioni l'errore tipico scende da 0,7 a 0,3 dB, quello del
decimo peggiore da 2,6 a 0,9.

*Un resto c'è sempre.* Un'eco tolta col livello sbagliato di 1 dB lascia una fila di colpi a −30 dB, che muoiono piano quanto l'eco stessa: 9,8 s invece di 2,5 nel caso peggiore. Anche il loro andamento si conosce: due
termini in più nella (5), uno per l'errore di livello (un colpo) e uno per quello di feedback (la fila), con un tetto.

*L'inverso non deve scappare.* Ciò che toglie una ripetizione ne rimette in circolo `m − G`; sotto il taglio dei bassi dell'anello `G` è zero, e con ripetizioni forti quanto il suono il giro non finirebbe mai. Perciò
nell'inverso il guadagno del giro si ferma a 0,95 (0,9 per chorus e flanger): di un'eco così forte un poco resta. Nelle manopole va il livello misurato.

Decidono tre testimoni: la distanza della (5) con l'uno e con l'altro collegamento; la coda, perché quello sbagliato la allunga sempre; e, a tempi uguali sui due lati, il confronto fra (3) e (3b). Se le ripetizioni passavano
per la stanza, il plug-in collega *DELAY → EARLY* e *DELAY → TAIL*.

## 4. Chorus e flanger (`SweepFinder`)

**La mappa.** Pezzi di 12 ms del segnale *laterale* si correlano col segnale centrale fino a 45 ms prima: con la sorgente al centro il lato contiene solo le copie
che si muovono. Si toglie la media di ogni ritardo su due secondi: resta ciò che si muove. In mono il centro si correla con sé stesso.

**Le tracce.** Una copia mossa da un LFO disegna una sinusoide sulla mappa `C(t, τ)`. La somma lungo tutte le sinusoidi possibili è

    S(D, A, r, p) = Σ_k C(t_k, D + A sin (2π r t_k + p)) = Σ_n Σ_q J_n (q A) Ĉ(q, n r) e^{i q D + i n p} ,  (4)

per lo sviluppo di Jacobi e Anger: dopo una sola trasformata bidimensionale, una piccola per ogni velocità e profondità dà tutti i centri e tutte le fasi insieme. (Le
pulsar nei sistemi doppi si cercano con lo stesso sviluppo.) Le tracce migliori si **rifiniscono sulla mappa stessa**, come sinusoide e come triangolo: la somma di
una traccia vera cresce ancora di 3–5 volte, quella di una falsa no. È la *chiarezza*.

**Prova.** Il ritardo mobile si disfa e il suono deve diventare più semplice, oltre quanto lo semplifica lo stesso pettine fermo. Sotto 1,5 kHz una melodia può passare per
un pettine che si muove (i suoi armonici lo sono): decidono le ottave superiori, fino a 5 e poi a 8,5 kHz. Si accetta se vale una di tre condizioni:

| | più semplice di | chiarezza | costanza negli 8 ottavi della registrazione |
|---|---|---|---|
| forte | 0,06 | — | mediana > 0,5 e quarto > 0,25 della media |
| chiaro | 0,005 | > 14 e > 1,7 volte la traccia più chiara altrove | mediana > 0,6, quarto > 0,25 |
| chiarissimo | 0,01 | > 25 e > 1,75 volte | mediana > 0,6 |

Una nota tenuta con vibrato è anch'essa un pettine che si muove, ma senza fine: miscela o feedback al limite si rifiutano. E in un loop la melodia rifà la stessa strada a ogni giro, come un LFO in tempo: se la
registrazione somiglia a sé stessa un periodo prima (correlazione degli spettri sopra 0,8), si rifiuta.

**La miscela vera.** Come per l'eco (§3): accanto a una stanza si prova anche a disfare il chorus sul solo centro, e si tiene la forma che lascia il suono più semplice; poi si mette nella registrazione un chorus **noto**, che
fa lo stesso movimento un quarto di giro dopo e attorno a un altro ritardo, e si vede di quanto lo si sente più basso (`trueMix`). Su 31 chorus accanto a stanze l'errore mediano passa da −3,5 a 0,0 dB, quello tipico da 3,5 a
0,3, quello del decimo peggiore da 10,8 a 3,2: i peggiori sono i chorus coi lati in fase in una stanza forte, che il lato non può testimoniare.

*Un'ambiguità innocua*: `1 + a z` e `1 + z / a` hanno lo stesso modulo a meno del volume. Un flanger con `|mix − feedback| > 1` si ritrova come il suo gemello a fase minima, che suona uguale.

Il chorus del plug-in era solo *Ensemble* (voci che si muovono ognuna per conto proprio): un chorus ordinario non era raggiungibile. La 0.7 aggiunge il modo **Classic**
([MODULATION.md](MODULATION.md)).

## 5. La stanza (`RoomFinder`, `Ear`, `ArrivalFinder`)

### 5.1 La legge del decadimento

In un campo diffuso le energie si sommano. In ogni terzo d'ottava, a passi di 10,7 ms, con `s` l'energia del suono diretto:

    y[n] = s[n] + Σ_j p_j s[n − j] + r Σ_k (1 − a) a^k s[n − 9 − k] + rumore ,     a = 10^(−6 passo / T60) .   (5)

`T60`, `r` e i pesi `p` dei primi 85 ms sono quelli che rendono `y` più probabile. L'energia di un campo diffuso ha la dispersione di un χ²: la distanza giusta è quella di
Itakura e Saito. Manca solo `s`.

**Una stanza sola.** Dove si sente poco, un resto di rumore passa per una coda senza fine e la fine di un suono per una cortissima. Ma il decadimento di una stanza cambia piano da un'ottava all'altra: si
provano 18 tempi per ottava (da 0,1 a 16 s) e si sceglie la strada che spiega meglio tutte e nove insieme, con uno scarto tipico del 35 % fra vicine (programmazione dinamica). L'evidenza di un'ottava conta quanto vi si
sente, e mai più di un tetto. Sotto i −68 dB dal momento più forte un resto non dice più nulla: è come rumore. E dove i dati tacciono — una stanza corta di cui si sentono solo le prime riflessioni — una stanza da un
secondo è più probabile di una da 0,1 o da 16: una probabilità a priori larga (un fattore 3,3 in più o in meno) che pesa solo lì.

**Il rumore è una parte come le altre.** Fruscio, ronzio e aria della stanza dove si è registrato non rispondono al suono. Con un livello di rumore stimato una volta sola, e basso per prudenza, ciò che ne avanzava passava per una coda
senza fine: con un fruscio 50 dB sotto la voce, nel decimo peggiore dei casi, un decadimento a 8 kHz dodici volte troppo lungo. Ora il rumore di ogni banda è un termine della (5) che si adatta con gli altri, fra il più quieto istante
sentito e tre volte la media del ventesimo più quieto: lo stesso decimo sbaglia del 56 %, il caso tipico passa dal 26 al 6 %. Sulle registrazioni pulite non cambia nulla.

**Un taglio non è una stanza.** Dove un file è digitalmente muto c'è una di due cose. O il suono si è **spento da solo** (un istante prima era già 60 dB sotto il massimo), e quel silenzio è la prova migliore di una coda corta: resta e conta.
O qualcuno ha **tagliato** — il principio, la fine, un silenziamento a metà nota — e allora non c'è nulla da sentire: per la legge quegli istanti non esistono, e dietro di essi nessuna coda risponde a ciò che stava prima; per la freccia del
tempo (§5.3) non conta nessun istante che ne abbia uno in vista; per l'orecchio sono come il bordo del file. Prima un solo buco di 0,7 s gli faceva credere asciutti i dieci secondi attorno: un suono che finisce di colpo sembra la prova
che la stanza non c'è.

### 5.2 L'orecchio: una rete che dice una cosa sola

Una rete minuscola (1,9 milioni di pesi, 3,7 MB, nel plug-in; una frazione di secondo per 10 s di suono) dice **quanta parte di ogni istante e banda è suono diretto**. Non vede mai un tempo di
decadimento e non deve sapere che cosa sia: lo legge la (5) da ciò che resta. Così non può *inventare* una stanza che non c'è, e una stanza mai vista non la mette in difficoltà. Ascolta **due volte**: la
seconda sapendo quanta energia la prima stima della stanza prevede in ogni istante.

25 bande per centro e lato, quattro istanti alla volta (43 ms), 8 blocchi di convoluzioni dilatate in entrambi i versi del tempo (circa 10 s di contesto). Addestrata su stanze sintetiche — rumore stereo che
decade con tempi e livelli a caso per ottava, prime riflessioni, pre-delay — attorno a voci, canto, note singole e strumenti asciutti con licenza libera (THIRD_PARTY_NOTICES.md). Come: §9.

**Senza rete** (interruttore NEURAL spento, o una build senza pesi). In stereo testimonia il **segnale laterale**: una sorgente al centro non vi compare, la stanza sì, e al centro la stanza è forte quanto di
lato a meno di una costante per banda, che si vede dove la sorgente tace. In mono resta una regola: la sorgente o suona, col livello che cammina a caso, o tace; ogni coppia di decadimento e livello si pesa contro questo.

### 5.3 La freccia del tempo

Quando risponde la stanza? È il pre-delay, sono le prime riflessioni: ciò che più distingue uno spazio da un altro, e ciò che le energie dicono peggio, perché una nota che sfuma
somiglia a una stanza che comincia subito.

Ogni istante si predice, bin per bin (finestre di 10,7 ms), dai 213 ms che lo precedono **e dai 213 ms che lo seguono**:

    z(t) = Σ_{l = −40..40} g(l) m(t − l) ,                                                              (6)

pesando ogni istante con l'inverso del livello che `z` ha in quel momento (verosimiglianza, come in (1)). `m` è il segnale centrale. `z` è il segnale laterale — che con la sorgente al
centro non contiene altro che la stanza — oppure, in mono, il centro stesso.

Un suono che dura, un ritmo, un'altezza somigliano al proprio futuro quanto al proprio passato. **Una stanza segue e non precede mai.** Dunque

    p(l) = |g(l)|² − |g(−l)|² ,     l > 0 ,                                                             (7)

è la stanza e nient'altro, qualunque cosa faccia la sorgente. Senza la sottrazione il metodo non funziona affatto (distanza dalla verità 0,35–0,6 invece di 0,02–0,09); con essa dà
l'arrivo dell'energia a 5 ms di passo. Non c'è nulla di addestrato.

Il livello segue: la (5) è affidabile dopo i primi 53 ms, prima contiene gli errori di `s`; da lì la (7) dice quanta energia è arrivata prima.

**Con un microfono solo** la (7) è sorda ai primi 10–15 ms, e in una stanza vera è lì che cadono quasi tutte le prime riflessioni: la copia aveva la coda giusta (entro 0,5 dB dopo 50, 100 e 200 ms) ma 3,5 dB di energia in
meno dopo 16 ms. Conta allora anche ciò che sente la legge (5), tolto quello che l'orecchio lascia di un suono asciutto e **mai più di quanto una stanza vera abbia**. Quanto, lo dicono 44 stanze misurate: le prime
riflessioni sono la legge della coda portata indietro fino al suono diretto, più 1,4 dB fra 5 e 21 ms e 0,5 dB fra 21 e 59 ms, quasi sempre entro 2 dB.

## 6. Dalle misure alle manopole (`SpaceFinder`)

- **Decadimento**: Decay, Low e High Decay danno la forma che tre bande possono dare, il decay EQ a ottave il resto. Un'ottava in cui non si sente nulla segue i vicini.
- **Modello**: un clic passa per i sei modelli a cinque grandezze, prime riflessioni e coda separate. Vincono modello, grandezza, pre-delay ed equilibrio la cui energia arriva come (7) (distanza di Hellinger).
- **Tono**: la differenza fra i livelli per ottava, sulle EQ di Early e Late.
- **Larghezza**: *Width*. Con un effetto accanto la porta il riverbero da solo, una banda delle sue EQ sul lato (*Side*): *Width* agisce su tutto il wet e stringerebbe anche l'eco.
- **Effetti**: nei termini esatti dei nostri motori. Un flanger porta con sé il suono diretto: *Dry* si spegne. Il *Manual* del flanger arriva a 10 ms: più in là suona il chorus.

**Che cosa si prende.** Una parte scelta **diventa com'è sulla registrazione, anche quando non c'è**: nessun riverbero, nessuna eco, nessun chorus vogliono dire spenti, e con *SPACE* si spengono anche convoluzione e
diffusore, che sarebbero una seconda stanza sopra la copia. Una parte non scelta resta all'utente **e suona come prima**: se *Wet* si sposta, l'uscita di ciò che resta si sposta al contrario, e *Wet* sale quanto serve.
Fra le parti prese passa solo ciò che passa sulla registrazione, e uno slot della matrice di modulazione che muoverebbe una manopola della copia si azzera.

**Il suono diretto non deve sparire.** Con *Dry* tutto giù ci sono due casi. O un flanger porta il suono diretto (`soundThroughFlanger`), e se quel flanger si spegne *Dry* torna su; o il plug-in è su una mandata, e allora
*Dry* resta giù. Se dopo *APPLY* si gira *Wet* a mano, un interruttore che lo sposta ne conserva la distanza.

**Il plug-in si riascolta.** Il suono diretto estratto dalla registrazione passa per il nostro motore con le regolazioni proposte, e le stesse orecchie misurano il risultato. Ciò che sentono di
diverso si corregge; tre giri. **Quello che le orecchie sbagliano lo sbagliano due volte**, e nella differenza sparisce. Per esempio una coda corta lascia tracce che allungano il decadimento misurato: lo allungano anche
nella copia, e la correzione rimette le cose a posto. Per l'arrivo dell'energia l'errore si conosce perfino da solo: della copia si sa che cosa fa davvero.

Eco e chorus restano fuori da questo giro: il loro livello è già quello vero (§3 e §4), sulla copia si tolgono esattamente, e correggerli lì li peggiorava. Se il suono asciutto è al centro, nella prova suona solo il centro.

La **percentuale** mostrata è quanto le due misure si somigliano (decadimento, livello, arrivo, effetti), non una promessa sul gusto.

## 7. Nel plug-in

Pagina *TAKE THE SPACE*, oppure un file lasciato sulla metà destra della finestra (la sinistra lo carica come risposta all'impulso). *APPLY* è un passo di annulla. Dopo, gli interruttori
agiscono subito: ciò che non si vuole più torna com'era **prima**, e ciò che l'utente ha girato nel frattempo resta suo. L'analisi si può fermare; chiudere la finestra non la interrompe. Il
filo audio non fa nulla in più.

## 8. Misure

*(Arrivano con la rete definitiva: per ora il plug-in contiene quella di prova, addestrata 8 minuti.)*

## 9. L'addestramento

`Research/Python/space/ear.py` (rete, dati, addestramento), `rooms.py` (stanze), `export_ear.py` (pesi nel plug-in). Una scheda da 6 GB basta.

**Perché è veloce.** L'orecchio sente solo energie, e l'energia di un suono `d` in una stanza `r` di livello `g` è esattamente

    |d + g r|² = |d|² + g² |r|² + 2 g Re (d r*) .                                                       (8)

Bastano tre numeri per istante e banda, tenuti sulla scheda, per ricomporre lo stesso esempio a ogni livello, colore e larghezza **senza rifare il suono**: 3 000 esempi pronti in 40 s, poi un passo costa poco più della rete, circa 13
al secondo con 32 esempi da 11 s. In 8 minuti la rete ascolta 600 ore di suono. Mentre gira, esempi nuovi prendono il posto dei più vecchi e un filo a parte legge altre registrazioni. Muon per le matrici, AdamW per il
resto, 16 bit, media dei pesi.

**Le stanze.** Tre su quattro si calcolano: rumore stereo che decade con tempi e livelli a caso per ottava, prime riflessioni, pre-delay. Un quarto degli esempi sta in **63 ambienti misurati** (uffici, aule, scale, bagni, cucine, una
ex chiesa; licenze libere, THIRD_PARTY_NOTICES.md), con un microfono solo, ognuno un poco più grande o più piccolo del vero. Delle risposte misurate si prende soltanto ciò che segue il suono diretto: 2,5 ms di suono
diretto non possono contenere i bassi, e una rete che imparasse da quelli chiamerebbe riverbero tutti i bassi. Gli ambienti in cui si fanno gli esami (ACE, TH Köln, Arni) non vi entrano.

**Come le registrazioni sono davvero.** Sull'energia di ogni esempio si aggiunge a costo quasi nullo ciò che le registrazioni finite hanno: il rumore dei luoghi (più forte nei bassi, irregolare, che respira, col ronzio della rete elettrica)
in sei esempi su dieci, un compressore in uno su tre; e sei sorgenti asciutte su dieci suonano fino a un sesto più veloci o più lente, come fossero altre voci e altri strumenti.

**Che cosa hanno insegnato le prove da 8 minuti** (perdita su registrazioni mai sentite; più bassa è meglio):

| | perdita |
|---|---|
| un milione di pesi, 2,5 ore di suoni asciutti, stanze da effetto | 1,273 |
| + 35 % di stanze naturali | 1,231 |
| + le registrazioni cambiano ogni minuto (15 ore) | 1,195 |
| + rete più larga (1,9 milioni) | 1,185 |

Poi l'esame è cambiato (stanze nuove, e accanto a quello pulito uno con rumore e compressore), e la migliore è stata rimisurata:

| | pulito | come le registrazioni sono |
|---|---|---|
| la migliore di prima | 1,107 | 1,176 |
| + rumore dei luoghi veri | 1,075 | 1,119 |
| + compressore, + velocità diverse | 1,053 | 1,091 |
| + esempi nuovi in numero doppio | 1,045 | 1,078 |

Infine l'esame che conta: 128 registrazioni in stanze misurate mai usate per imparare, un microfono, da 450 Hz in su.

| | perdita in stanze vere |
|---|---|
| la migliore di prima | 1,216 |
| + rumore, compressore, velocità, esempi nuovi | 1,151 |
| + un quarto di stanze misurate | **1,069** |

La varietà vale più del tempo e della grandezza: ciò che rende l'esercizio più difficile migliora anche le registrazioni facili. E niente vale quanto il vero: le stanze calcolate, pur scelte «naturali», erano troppo regolari. Le prove hanno trovato anche tre strade che non servono: insegnare alla rete quando arriva la stanza (§5.3), insegnarle le ripetizioni di un'eco (§3), passi da un istante solo (metà
velocità, meno contesto).

*(La rete definitiva arriva con la 0.7.0.)*

## 10. Limiti

- Una stanza più debole di −33 dB sotto il suono diretto non si prende: non si sentirebbe.
- **Chorus con i lati in fase dentro una stanza lunga**, flanger sotto 0,5 ms di profondità su una voce sola: a volte non si trovano. Si preferisce non trovarli che inventarli.
- Riverberi con porta (gate), al contrario, shimmer, più riverberi insieme: la legge (5) non li descrive. Se ne ottiene il decadimento medio.
- Il plug-in copia *misure*, non il codice o la risposta di un altro prodotto: la grana della coda resta la sua.
- Un brano finito ha spesso più spazi insieme; si prende quello che si sente di più. Funziona meglio con una sorgente sola.
