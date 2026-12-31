# ZYGOTE REVERB — Rete a ritardi retroazionati (FDN)

> Dalla v0.6 questa è la rete dei motori **Classic 0.3, 0.4 e 0.5**. La v0.6 usa un anello di strati passa-tutto ([RING_THEORY.md](RING_THEORY.md)), la v0.7 la coda
> tessuta ([WEAVE_THEORY.md](WEAVE_THEORY.md)). Dove questo documento dice *Current* si intende la v0.5 (o la v0.4, dove è scritto).
> Interpolatore (§7), progetto del decadimento (§3), shimmer (§10) e correzione tonale (§11.3) sono comuni alle due reti.

Implementazione: `Source/DSP/Reverb/FDN/` (`FeedbackDelayNetwork`, `FdnDesign`, `FdnKernel*`,
`FractionalInterpolator`, `PitchVoice`). Fonti: Jot & Chaigne 1991; Rocchesso & Smith 1997;
Schlecht & Habets 2016/2017 (arXiv 1606.07729) e 2020 (arXiv 1912.08888); Paranjpe (US 2002/0067836,
domanda mai concessa: ritardi dentro la matrice, prior art); J.O. Smith, *Physical Audio Signal
Processing* (CCRMA). Sintesi e riferimenti completi in [RESEARCH.md](RESEARCH.md).

Dalla v0.4 la rete ha due configurazioni: **Classic 0.3** (letture Hermite, matrice semplice, una sola
presa d'uscita per linea) e **Current** (interpolatore passivo, scattering, prese multiple, pendenze). La
prima è verificata campione per campione contro un'implementazione di riferimento della rete v0.3.

## 1. Struttura

    s[n] = A(z) y[n] + b_L x_L[n] + b_R x_R[n]      A ortogonale, o parauntaria (scattering)
    d_i[n] = s_i[n − m_i(n)]                          ritardi frazionari modulati
    y_i[n] = H_i(d_i)[n]                              filtro di attenuazione della linea i
    out_L = c_L^T y,  out_R = c_R^T y                 righe d'uscita ortogonali

Da 4 a 32 linee (potenza di due). L'uscita dipende dall'ingresso solo attraverso le linee (almeno 24
campioni): la rete calcola quindi 16 campioni in anticipo con i kernel vettoriali mentre raccoglie
l'ingresso di quei campioni. Stesso risultato, latenza zero.

## 2. Matrici di feedback e vettori d'uscita

- **Hadamard** (default): `A = H_N/√N`, applicata con le farfalle di Walsh-Hadamard (N log₂N somme).
- **Householder**: `A = I − (2/N) 1 1ᵀ`, 2N operazioni, mescolamento più debole per N grandi.

Entrambe sono ortogonali (`‖A x‖ = ‖x‖`): senza filtri la rete è priva di perdite e il decadimento
dipende solo dai filtri. I test verificano la conservazione della norma (errore < 10⁻¹² relativo).

Ingresso: il canale sinistro entra nelle linee pari, il destro nelle dispari, con i segni di due righe di
Hadamard (energia unitaria per canale). Uscita: due righe ortogonali di Hadamard **moltiplicate per un
segno fisso per linea** (`outputSign`, 4/8/16/32 linee). Senza quei segni ogni uscita coinciderebbe con
un solo elemento del prodotto di feedback; con i segni ogni uscita li mescola tutti (nessuno pesa più di
0,75, 0,25 con 16 linee) e L/R restano ortogonali, cioè scorrelate nel campo diffuso. I segni valgono
anche per il motore Classic: cambia la struttura fine della coda, non livello, decadimento o densità
(motivo in [RESEARCH.md](RESEARCH.md), addendum v0.4).

## 3. Decadimento dipendente dalla frequenza

Filtro di attenuazione della linea `i`: `H_i = g_i · LS_i · HS_i` più il decay EQ (10 bell d'ottava e 2
bande parametriche, [EQ.md](EQ.md) §5). La perdita in dB richiesta è proporzionale alla lunghezza
effettiva del passaggio (linea + ritardo medio di scattering + voce di shimmer), quindi ogni percorso
di ricircolo decade allo stesso modo.

Dalla v0.4:

- **progetto a passi**: mentre la rete suona, un nuovo decay EQ è calcolato una linea alla volta (circa
  3000 linee al secondo) invece che tutto insieme. Un controllo in movimento costava 0,66 ms con 16
  linee e 1,3 ms con 32 *per blocco* nella v0.3; ora ~10 µs per linea, distribuiti;
- **pesi giusti**: conta l'errore *relativo* della perdita (che è l'errore di T60), quindi ogni punto del
  progetto pesa 1/perdita²; fra due centri l'eccesso di decadimento oltre il 10 % è penalizzato e il
  sistema risolto di nuovo;
- **perdita delle letture**: la piccola perdita media dell'interpolatore modulato è sottratta dal
  bersaglio.

Errore sul suono renderizzato (media di 6 dimensioni della sala, T60 2 s, terzo d'ottava): entro il 4 %
con modulazione, contro il 12 % della v0.3 (VALIDATION §8). Il display DECAY disegna `reverberationTime(f)`
della stessa rete: filtri, scattering e perdita delle letture compresi, una curva per pendenza.

## 4. Progetto dei ritardi

Lunghezze: numeri primi crescenti distribuiti geometricamente tra `m_min` e `m_max` del modello, scalati
dalla dimensione. Vincoli:

- **densità modale** (regola di Schroeder riportata da J.O. Smith): `Σ m_i ≥ 0,15 · T60 · fs`. Il motore
  Current raddoppia le linee (fino a 32) finché il ritardo totale è almeno il **doppio** del minimo, e
  allunga l'intervallo (fino a 300 ms) solo per il minimo; con più pendenze ogni gruppo deve rispettare la
  regola da solo;
- **mutua primalità** delle lunghezze;
- **livello**: il livello d'uscita non dipende più dal numero di linee (nella v0.3 scendeva di 3 dB a ogni
  raddoppio).

Un cambio di lunghezze (dimensione, linee) sfuma in 20 ms letture e prese d'uscita: niente salti (§6).

## 5. Diffusione

Prima della rete: cascata di 3–8 allpass di Schroeder per canale, con ritardi in rapporti irrazionali
tra loro e coefficiente (0–0,8) controllato da *Diffusion*. Nel motore Current la rete è densa da sola,
quindi i diffusori sono più corti (0,4 volte) e sbavano meno gli attacchi.

## 6. Stabilità e cambi di parametro

Con `‖A‖₂ = 1` e `max_ω |H_i(e^{jω})| < 1` per ogni linea il guadagno d'anello è una contrazione e tutti
i poli stanno dentro il cerchio unitario. `maxLoopGain()` misura questo massimo su una griglia
logaritmica (20 Hz – Nyquist), affinata attorno alle bande parametriche del decay EQ (che possono essere più
strette della griglia), ed è aggiornato linea per linea; comprende il guadagno massimo delle compensazioni
dello scattering. Una linea che un boost porterebbe a 1 è riportata a 0,9995. Letture, voci di shimmer, scattering e le loro dissolvenze sono
passivi (norma ≤ 1) o combinazioni convesse di operatori passivi: la dimostrazione vale anche mentre cambiano. Il bound del
nodo per l'analisi del grafo è `‖c‖ · √K / (1 − max_i |H_i|)` con K prese per linea.

**Cambi a suono in corso** (v0.4). Tutto si muove in 20 ms lungo `t²(3 − 2t)`, senza spigoli:

- *lunghezze e prese*: seconda lettura in dissolvenza; *matrice*: le due matrici in parallelo;
- *numero di linee*: le linee nuove partono vuote; quelle tolte non ricevono più nulla e suonano finché
  sono vuote, poi si fermano;
- *filtri di attenuazione*, cambi piccoli (fino a 2 dB di perdita per passaggio): i coefficienti vanno in linea retta dai
  vecchi ai nuovi, in 20–33 ms. Ogni punto intermedio è stabile: gli (a1, a2) stabili di un biquad formano un insieme
  convesso, e la matrice di stato di uno stadio SVF è lineare nei coefficienti e non espansiva agli estremi;
- *filtri di attenuazione*, cambi grandi (v0.5): stabile non vuol dire contrattivo. A metà strada fra due progetti lontani
  (decadimento da 30 a 0,1 s) il guadagno sui bassi può arrivare a 9,9. In 20 ms (v0.4) il tratto dura meno di un passaggio ma si
  sente uno scatto; in 200 ms la coda si gonfierebbe di 6–13 dB prima di spegnersi. Si passa quindi per **progetti completi**: le velocità di decadimento vanno in linea retta, cioè la perdita in dB per passaggio di ogni
  linea a ogni frequenza, e una linea dopo l'altra si riprogetta per il punto raggiunto, in 200 ms al più; l'ultimo giro è esatto. Il
  guadagno resta fra quelli dei due estremi. Vale per tutti i motori: i *Classic* restano identici al bit a controlli fermi;
- *guadagni di ingresso e uscita* e compensazioni dello scattering: scorrono;
- *profondità di modulazione*: scorre; gli LFO non ripartono più a ogni cambio di dimensione;
- *diffusori* prima della rete: letture, coefficiente e stadi in dissolvenza.

Più cambi nella stessa chiamata sono una sola transizione; un cambio durante una dissolvenza ne aspetta la
fine. Alla fine lo stato è identico a quello di una rete nuova (test, differenza < 10⁻¹²).

## 7. Interpolatore passivo

Una lettura a posizione frazionaria è un passa-basso la cui perdita dipende dalla frazione, e in una
linea che ricircola quella perdita si paga a ogni passaggio. Con la modulazione attiva la lettura Hermite
a 4 punti accorciava il decadimento degli acuti (48 kHz, T60 2 s: −7 % a 8 kHz, −19 % a 11 kHz, −43 % a
16 kHz). Il motore Current usa una tabella polifase di 128 fasi × 12 coefficienti ai minimi quadrati,
piatta fino a 0,65 Nyquist; ogni riga è divisa per il suo massimo in frequenza e fra due righe si
interpola linearmente: una combinazione convessa di risposte ≤ 1 resta ≤ 1, quindi la lettura è passiva
a ogni frazione. Perdita media a 16 kHz: 0,02 dB per passaggio contro 1,53 dB; T60 a 16 kHz entro l'1 %.

## 8. Modi di freeze

| Modo | Ingresso | Anello |
|---|---|---|
| Freeze | muto | guadagno per passaggio 1 − 10⁻⁶: la coda si sostiene (60 dB richiedono giorni) |
| Infinite | attivo | come sopra, con **regolatore d'energia**: oltre un'energia media di 0,05 per linea il guadagno d'anello scende a √(soglia/energia), quindi il livello non cresce senza limite |
| Near-Infinite | attivo | decadimento piatto di 90 s |
| Kill Input | muto | decadimento normale |

Passaggi in 50 ms. Con lo scattering attivo le compensazioni di guadagno vanno a 1 durante il freeze:
l'anello tenuto è esattamente senza perdite (test: energia costante entro 0,2 dB). La lunghezza di coda
comunicata all'host è infinita solo per i modi che tengono davvero la coda. Lo shimmer, che perde energia a
ogni passaggio, esce dall'anello mentre la coda è tenuta: la coda resta com'era al momento del freeze.

## 9. Pendenze del decadimento

Le linee si dividono in 2 o 3 gruppi (metà; metà, un quarto, un quarto) che non si scambiano energia (A
diagonale a blocchi, ogni blocco una Hadamard), ciascuno con il suo T60 e il suo livello iniziale: il
decadimento è una somma di esponenziali, come in ambienti accoppiati. Ogni gruppo prende lunghezze da
tutto l'intervallo. Il pannello SHAPE permette di **disegnare** la curva: `fitDecaySlopes` la approssima
con al massimo tre esponenziali (minimi quadrati non negativi, errore relativo) e mostra il risultato.
Con l'ingresso prima dello scattering (*Current*) i guadagni che compensano i ritardi della matrice toccano anche il primo passaggio:
per una pendenza molto breve la loro media quadratica supera 1, e l'ingresso di quel gruppo si divide per essa.
Una somma di esponenziali è convessa in dB: una gobba o uno stop improvviso non sono realizzabili, e
l'interfaccia lo dice con la distanza dal disegno.

## 10. Shimmer

Una linea su quattro può passare il segnale che ricircola attraverso un traspositore granulare (finestra
di Hann, 2 teste per rapporti ≥ 1, 4 sotto): ogni passaggio traspone di nuovo, quindi la coda sale (o
scende) per intervalli successivi. Con pesi convessi la disuguaglianza di Cauchy-Schwarz limita la norma
del traspositore; il guadagno lo riporta a ≤ 1, quindi lo shimmer sta nell'anello senza toccare la
dimostrazione di stabilità: non aggiunge mai energia. *Shimmer* attiva le linee una dopo l'altra, *Tone*
è un passa-basso (anche contro l'aliasing). La perdita media e il ritardo del grano entrano nel progetto
del decadimento.

## 11. Densità senza modulazione: scattering e prese multiple

- **Scattering**: `A(z) = H P D(z) H` con H Hadamard, P permutazione con segni e D(z) ritardi interi
  brevi (1–4 ms secondo il modello, scalati da *Diffusion*). Il prodotto di matrici ortogonali e ritardi
  puri è parauntario, quindi ancora senza perdite; ogni passaggio trasforma un'eco in N. P mantiene il
  mescolamento alle basse frequenze, dove D(z) → I e H·H sarebbe l'identità.
- **Prese d'uscita**: 4 punti per linea (l'ultimo alla fine), ciascuno a 1/√4 del livello e con il
  decadimento già dovuto a quella posizione. L'energia esce a regime dal primo istante invece che dopo un
  giro delle linee: è ciò che accorcia l'EDT delle sale grandi, e la densità cresce 4 volte più in fretta.

Effetto misurato senza modulazione (VALIDATION §2 e §8): ripetizione massima dell'autocorrelazione della
coda da 0,10–0,20 a 0,03–0,05; densità d'eco 0,9 in Hall 50 % da 64 a 17 ms.

### 11.1 Densità modale per struttura (v0.5)

Nella v0.4 stanze piccole e plate restavano metalliche: poche decine di modi per terzo d'ottava, quindi righe
isolate nello spettro della coda. La grandezza che conta è la somma dei ritardi *dell'intero anello*,
scattering compreso: con S secondi di ritardo totale ci sono S modi per hertz. Nel motore *Current* i ritardi
dello scattering portano la somma a **1,3 s** (oltre un modo per hertz), al più il 3 % del tempo di decadimento
così l'attacco non si allunga. Tre quarti dell'ingresso entrano prima dello scattering, un quarto entra
direttamente nelle linee.

Dispersione spettrale della coda (rumore gaussiano: 5,57 dB; di più = modi isolati): **5,9–6,3 dB su tutti i
modelli** contro un massimo di 10,3 dB (Ambience) e 8,2 dB (Plate) della v0.4. Costruzione dell'eco, EDT e livello
restano quelli della v0.4 (livello entro 0,2 dB rms su 216 regolazioni).

La memoria dello scattering è condivisa fra i cambi di struttura: una matrice nuova legge solo ciò che ha scritto da
quando è stata configurata e ogni ramo entra quando il suo ritardo si è riempito.

### 11.2 Movimento senza Doppler (*Motion*, v0.5)

Modulare i ritardi cambia l'intonazione: con *Modulation* al 30 % l'energia di un seno a 8 kHz che finisce fuori da
±0,5 Hz è a −10 dB. *Motion* muove invece la **matrice**. Le uscite di ogni coppia di linee (nello stesso gruppo di
decadimento) sono ruotate di

    θ_k(t) = Motion · (π/4) · sin(2π f_k t),   f_k = Mod Rate · (0,69 … 1,43)

prima del mescolamento: `A(t) = M G(t)` è ortogonale a ogni campione (matrice tempo-variante, Schlecht & Habets
2015), quindi la dimostrazione di stabilità non cambia. Coseno e seno sono lineari dentro ogni blocco di 16 campioni e
riportati sul cerchio unitario con un passo di Newton: una coda congelata con Motion al 100 % deriva di −0,017 dB in
5 s. Nessun ritardo cambia: le risonanze si spostano, l'intonazione no (a 8 kHz la dispersione è quella della coda
ferma, 0,03 cent). Quando le linee diminuiscono, quelle che si stanno svuotando continuano a girare con le altre.

### 11.3 Correzione tonale di Jot (*Tone Correction*, v0.5)

Una banda che decade più lentamente accumula anche più energia: `E(f) ∝ T60(f)`. La correzione è un EQ a dieci ottave
**dopo** la rete con guadagno `10 log10 (T60(1 kHz) / T60(f))`, limitato a ±12 dB, calcolato dal decadimento richiesto
(tre bande, decay EQ e bande parametriche). Cambia il colore, non la durata; il suo guadagno massimo entra nel limite del
nodo.

## 12. Verifiche automatiche

`FdnTests`, `FdnStructureTests`: T30 entro il 4–5 % per 8/16/32 linee; motore Classic identico alla rete
v0.3 di riferimento; kernel SSE2/AVX2 identici bit per bit; righe d'uscita ortogonali e mai uguali a una
riga della matrice; interpolatore passivo a ogni fase; T60 fino a 16 kHz con modulazione; scattering
senza perdite; prese; dispersione spettrale; matrice rotante (ortogonalità, deriva, intonazione); correzione tonale; pendenze (tempi e livelli); i quattro modi di freeze; shimmer (intervallo, nessuna
energia aggiunta); decay EQ a passi contrattivo a ogni istante e uguale al progetto immediato; cambi di
dimensione senza salti; cambi casuali di struttura, modo e shimmer in funzione, limitati e senza
allocazioni.
