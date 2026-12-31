# ZYGOTE REVERB — La coda tessuta (v0.7)

Implementazione: `Source/DSP/Reverb/Weave/` (`WeaveNetwork` rete, `WeaveTables` tabelle, `WeaveMotion` movimento, `WeaveSequence.cpp` la
sequenza disegnata), `Source/DSP/Reverb/LateNetwork.{h,cpp}` (scelta e passaggio fra le reti), `Research/Python/design_weave.py`
(il disegno). È il motore *Current*; l'anello della v0.6 resta com'era, al bit, sotto *Classic 0.6* ([RING_THEORY.md](RING_THEORY.md)).

Struttura, criteri del disegno, memoria che decade e movimento sono derivati qui. Che cosa esisteva già (convoluzione a blocchi,
riverbero nel dominio della frequenza, rumore a bassa autocorrelazione) e che cosa evitare è in
[research/research_notes/Coda calcolata dal vivo/engineered_tail_prior_art.md](research/research_notes/Coda%20calcolata%20dal%20vivo/engineered_tail_prior_art.md).

## 1. Il problema

L'anello della v0.6 suonava come un rumore gaussiano che decade: né toni né echi, ma con le irregolarità di ogni rumore. Il livello di
una banda larga `B` osservata per un tempo `T` oscilla di `4,34/√(BT)` dB, e due punti qualsiasi della coda si somigliano un po' per caso.
Una rete ricorsiva non può fare meglio, perché la sua risposta *emerge* dai modi: non la si sceglie.

Qui si rovescia: **si sceglie la risposta** — una sequenza stereo con le proprietà volute — e si costruisce la macchina che la suona con
un decadimento qualsiasi, modificabile in ogni istante come quello di una rete.

## 2. La sequenza

### 2.1 Un solo segnale complesso

Ingresso `x = L + iR`, coda `c = c₁ + i c₂`, uscita `y = x * c` (parte reale a sinistra, immaginaria a destra). La risposta 2×2 è

    H = ⎡ c₁  −c₂ ⎤
        ⎣ c₂   c₁ ⎦

Per una sorgente in qualsiasi posizione, `x = s·(cos θ + i sen θ)`, l'energia dell'uscita è `|c|²` a ogni istante: nessuna direzione è
favorita, e basta disegnare una sequenza invece di quattro.

### 2.2 Che cosa si chiede

133120 campioni per canale (2,77 s a 48 kHz), periodici. In ogni banda dell'orecchio e in ogni ottava, sia `z` il segnale analitico dei due
canali:

- **livello**: `|z₁|² + |z₂|²` costante nel tempo, per tutto ciò che varia più lentamente di un quarto della banda;
- **matrice**: `|z₁|²`, `|z₂|²` uguali e `z₁ z₂*` nullo, alla stessa maniera (più lenta): il livello resta fermo per *ogni* miscela dei canali;
- **ripetizione**: correlazioni nulle fino a 100 ms, dentro finestre di mezzo secondo;
- **note tenute**: `|H(f)|²` della sequenza già smorzata (T60 da 0,6 a 4,8 s) uguale da una frequenza alla vicina. Un suono fermo riceve
  così sempre lo stesso riverbero; nel rumore il livello di una nota dipende dalla nota (3,5 dB di dispersione). Si chiede soprattutto alla
  somma dei due canali, che è ciò che il movimento del §5 conserva;
- **canali**: stesso livello e nessuna correlazione, ottava per ottava e a ogni scarto fino a 1 ms.

### 2.3 Come si ottiene

1. *Proiezioni alternate* (24 giri, circa 15 s): a fette di tempo ogni banda viene moltiplicata per una matrice 2×2 lenta che ne riporta
   livello e prodotti incrociati a un multiplo dell'identità; a fette di frequenza lo spettro di finestre di mezzo secondo viene liberato
   dalle autocorrelazioni entro 100 ms. Ciascuna delle due disturba l'altra un po' meno ogni volta.
2. *Tutti i criteri insieme* con L-BFGS sulla scheda grafica (pochi minuti), ciascuno misurato come quota di ciò che ha un rumore.

Il criterio sulle note va scritto rispetto alla media locale: contro un valore fisso conviene abbassare di poco il livello
(`E[P²]` minimo per `μ = 1/(1+σ²)`), e la sequenza finiva 1 dB più debole all'inizio, udibile alla giuntura del §3.3 come un gradino.

La sequenza è scritta nel sorgente a 16 bit (il suo errore è 90 dB sotto). A 88,2 e 96 kHz si raddoppia (metà banda disegnata, sopra i
24 kHz rumore), a 176,4 e 192 kHz due volte.

## 3. La memoria che decade

### 3.1 Struttura

Convoluzione a partizioni uniformi, ma con gli **spettri dell'ingresso che perdono energia mentre invecchiano**. A ogni passo di `B` campioni

    X_k ← a_k X_k ,     a_k = 10^(−3B / (fs·T60(f_k)))
    Y   = Σ_p X^(n−p) · (e_k C_p + s_k D_p)                 p = 0 … 71

`C_p` è lo spettro della partizione `p` della sequenza, `D_p` quello della stessa partizione moltiplicata per una rampa da −1 a 1. Dentro
la partizione il decadimento `e^(−xv)`, `v ∈ [0,1]`, è reso dalla sua media `e = (1 − e^(−x))/x` e dalla sua pendenza
`s = 3(2(1 − e^(−x)(1+x))/x² − e)` (primi due polinomi di Legendre).

Ne segue che *qualsiasi* curva `T60(f)` è esatta, bin per bin, senza filtri da progettare; e che un cambio di decadimento agisce sul suono già
in memoria da quel momento in poi, come in una stanza a cui si cambiano le pareti.

| A 44,1/48 kHz | campioni |
|---|---|
| trasformata `N` | 4096 |
| passo `B` | 1792 (37 ms) |
| rampa fra blocchi | 256 (i blocchi si sovrappongono con pesi che sommano a 1) |
| guardia | 128 per lato |
| testa | 4096 (85 ms) |
| memoria | 72 partizioni, 2,69 s |

(×2 fino a 120 kHz, ×4 oltre.)

**Guardia.** Moltiplicare per pesi che variano in frequenza allarga ogni blocco nel tempo. Con curve ordinarie l'allargamento sta nella
guardia; con curve estreme (un'ottava a ×0,3) la supera e ai bordi del blocco nascono gradini a −55 dB. Rimedi: la curva passa fra i centri
d'ottava senza spigoli (`DecaySpec::time (f, true)`) e i primi e ultimi 128 campioni di ogni blocco sfumano. Residuo: sotto −119 dB nella
coda di tutte le curve provate, salvo quando gli acuti estremi suonano più a lungo del resto, dove è suono vero.

### 3.2 La testa

Fino a 85 ms la stessa sequenza passa per una convoluzione diretta (64 campioni), partizioni di 64 e poi di 256: latenza zero. Qui il
decadimento è già dentro il nucleo, sommando dodici bande con la loro perdita; un nucleo nuovo entra in 30 ms. *Diffusion* sotto il 60 % vi dirada
i primi 85 ms in grani sempre più fitti.

### 3.3 Oltre la memoria

Il blocco che esce dopo 72 passi torna suono e rientra all'inizio, col piano stereo girato di 90°. Il giro ha guadagno
`10^(−3·2,77/T60) < 1`: contrae sempre. Una sola lunghezza per tutte le frequenze e nulla di dispersivo sul ritorno. La giuntura sta entro 0,1 dB.

### 3.4 Freeze

`a_k = 1`, spettri piatti, ingresso muto (o no, secondo il modo): i blocchi si ripetono senza perdite. Il primo passo restituisce a ciascun
blocco ciò che gli era stato tolto in anticipo (i pesi d'ingresso contengono già il decadimento fino all'età della testa); si legge dai pesi che
il blocco ha avuto davvero, non dalla curva del momento, che può essere appena cambiata. Il suono già in viaggio si rialza con una sola
curva di guadagno, mai più di quanto abbia perso; quando il freeze finisce, anche a metà, la curva torna a uno in 40 ms (due freeze brevi di fila si sovrappongono, e i guadagni
si moltiplicano). *Infinite* tiene un regolatore sulla potenza d'uscita; *Near-Infinite* perde 60 dB in 90 s. Un freeze già acceso quando il suono comincia non ha nulla da tenere: l'ingresso resta chiuso.

Il decadimento si legge **una volta per passo**, all'inizio del disegno dei pesi: ciò che si imposta mentre il disegno è in corso aspetta il passo dopo. Mescolare due curve nello stesso passo lasciava
metà delle frequenze col decadimento vecchio.

## 4. Livello, modelli, passaggi

- Livello: la densità d'energia per secondo dell'anello, `1/(16·t_giro·fs)`: passare da un motore all'altro non cambia il volume (entro 0,3 dB).
- I sei modelli si distinguono per riflessioni, curva, livello, diffusione e per una rotazione del piano stereo.
- *Shimmer* e *Decay Slopes* hanno bisogno di un anello vero: con quelli accesi suona la rete della v0.6. Nel passaggio la coda vecchia
  finisce da sola mentre la nuova comincia. Con un decay EQ i filtri dell'anello costano: si calcolano prima, un po' alla volta, mentre la coda vecchia suona ancora da sola (11 ms).

## 5. Movimento

Modulare i ritardi di una rete ne guasta la regolarità, perché ogni linea si muove per conto suo. Qui il movimento è un **passa-tutto a due
canali dopo la coda**: 3, 5 o 7 stadi (*Density*), ciascuno una rotazione di 45° del piano stereo e due ritardi lenti opposti,

    U(ω, t) = Π R(45°) · diag( e^(−iωd(t)) , e^(+iωd(t)) )

Ogni stadio è unitario a ogni frequenza e a ogni istante: il livello complessivo di una nota resta fermo, ciò che si muove è la sua posizione fra le
orecchie, diversa per ogni frequenza — come la polarizzazione della luce in una fibra. I ritardi vanno in versi opposti, quindi l'intonazione non
ondeggia in blocco. *Motion* gira il piano prima e dopo la catena. La profondità è tarata perché una nota tenuta si allarghi quanto prima
(Hall, 30 %: 0,25 Hz a 1 kHz). La catena prende 4,4 ms, che le vengono dati in anticipo: la coda non si sposta. Gli stadi si dividono quell'anticipo: più sono, meno può muoversi ciascuno, e la profondità segue
il numero di stadi **al lavoro**, non quello appena chiesto.

## 6. Costo

Una trasformata in avanti, una indietro (due quando la memoria è piena) e 72 prodotti complessi di 4096 punti ogni 37 ms, spezzati in porzioni ogni
64 campioni in modo da non avere picchi; più la testa. Le tabelle (una per frequenza di campionamento) sono condivise fra le istanze. Il carico sulla CPU
**non è stato misurato** in questa versione.

## 7. Stabilità

Senza freeze ogni bin perde energia a ogni passo e il giro completo contrae; il movimento conserva l'energia. Limite del guadagno per
l'analisi del grafo (`gainBound`): per ciascuna di 64 fette dello spettro, somma dei picchi delle partizioni pesati dal decadimento. Prova: 24 semi
di 400 cambi casuali ciascuno (tutti i comandi, freeze compreso, curve da ×0,2 a ×6), picco limitato e nessuna allocazione.

## 8. Misure

Rete da sola, 48 kHz, una resa per riga:

| | livello attorno al proprio decadimento | per ottava, 20 ms | per ottava, 100 ms | ripetizione | dispersione spettrale | note tenute |
|---|---|---|---|---|---|---|
| Hall, ferma | 0,13 dB | 0,21 | 0,15 | 0,019 | 5,24 dB | 0,3 dB |
| Hall, modulazione 30 % | 0,13 dB | 0,22 | 0,15 | 0,022 | 5,45 dB | 0,6 dB |
| Room, ferma | 0,14 dB | 0,21 | 0,18 | 0,027 | 4,57 dB | 0,3 dB |
| Room, modulazione 30 % | 0,14 dB | 0,21 | 0,17 | 0,025 | 4,87 dB | 0,5 dB |
| 6 s | 0,14 dB | 0,22 | 0,16 | 0,016 | 5,60 dB | 0,7 dB |
| anello v0.6, Hall 30 % | 0,34 dB | 0,96 | 0,96 | 0,029 | 5,53 dB | 3,3 dB |
| anello v0.6, Room | 0,31 dB | 1,06 | 0,86 | 0,042 | 5,14 dB | 3,6 dB |

Con la modulazione accesa la ripetizione dipende dal momento in cui arriva il suono: nella Hall dentro il plug-in, cinque partenze diverse danno da
0,020 a 0,031.

Come si leggono: *livello attorno al proprio decadimento* è lo scarto tipico del livello ogni 20 ms dalla sua curva liscia; *livello per ottava* è
in rapporto a un rumore dello stesso colore (1 = come il rumore); *ripetizione* è la correlazione tipica della coda con sé stessa (il limite della
misura è circa 0,016); *note tenute* è la differenza di livello fra una nota e la vicina, sommando le due orecchie.

## 9. Prove automatiche

`Tests/Unit/WeaveNetworkTests.cpp`: uniformità contro il rumore, decadimento per ottava, giuntura, livello uguale all'anello, freeze nei quattro
modi, cambi di decadimento sotto un tono (nessun clic), movimento che conserva il livello, indipendenza dai blocchi dell'host, stessa coda a
44,1–192 kHz, passaggi fra le reti, limiti sotto cambi casuali, assenza di allocazioni.
