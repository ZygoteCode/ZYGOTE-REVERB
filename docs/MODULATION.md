# ZYGOTE REVERB — Delay, ping-pong, chorus, flanger e modulazione

Implementazione: `Source/DSP/Delay/`, `Source/DSP/Modulation/`. Fonti principali: Dattorro, *Effect
Design* parti 1–2 (JAES 1997); Laakso et al., *Splitting the unit delay* (IEEE SPM 1996); J.O. Smith,
*Physical Audio Signal Processing*; Chowdhury (DAFx 2019) per i modelli a nastro. Dettagli in
[RESEARCH.md](RESEARCH.md).

## 1. Interpolazione

Tutte le letture modulate usano l'interpolazione Hermite cubica a 4 punti (MATHEMATICAL_MODEL §2):
nessuno stato interno (niente transitori di commutazione, a differenza dell'allpass di Thiran),
guadagno ≤ 0 dB a ogni frequenza (sicura nei cicli di feedback), perdita a 10 kHz molto inferiore alla
lineare.

*Delay Interpolation* (v0.5) offre per delay e ping-pong anche la lettura **Lagrange** del terzo ordine: più piatta negli
acuti per ripetizioni ferme fra due campioni. Hermite resta il default (nessuna discontinuità della derivata quando il
tempo si muove).

## 2. LFO

Forme: sinusoide, triangolo, dente di sega, random liscio (bersagli casuali interpolati con il coseno,
uno per ciclo), sample & hold. Le forme discontinue passano un one-pole di 2 ms (un gradino nella
modulazione del ritardo è un gradino di pitch, cioè un click). I generatori casuali sono xoshiro128**
con seme: stesso seme, stesso movimento (preset riproducibili). Variazione di pitch di una lettura
modulata: `Δf/f = −dτ/dt`.

Dalla v0.6 (`ControlRateLfo`) un LFO cambia senza fermarsi: una frequenza nuova si raggiunge in circa 100 ms, una forma o una fase nuova
prende il posto della vecchia corsa con una dissolvenza di 50 ms. Forma, frequenza e fase a riposo sono quelle di prima.

## 3. Delay

Per canale `c`:

    r_c = read_c(τ_c + wow + flutter)                 lettura Hermite
    f_c = sat( HP( LP( D_c(r_c) ) ) )                 percorso di feedback (D = diffusore allpass)
    w_c = x_c g_in + fb ((1 − k) f_c + k f_c')        k = cross-feedback
    y_c = r_c (1 − duck) + tap                        con Reverse: B(w_c) al posto di r_c (§3.3)

- Modalità: stereo, mono, multi-tap (4 tap ritmici a 1/4, 1/2, 3/4, 3/2 del tempo, con livello e pan a
  potenza costante; i tap non rientrano nel feedback).
- Sincronizzazione: divisioni da 1/64 a 2/1, puntate e terzinate, dal tempo dell'host.
- Cambi di tempo: cinque leggi, §3.2.
- Saturazione: `tanh(k x)/k` con `k = 1 + 4·drive` — pendenza unitaria nell'origine e ≤ 1 ovunque.
- Ducking: inviluppo di picco dell'ingresso, riduzione `clamp((range/12)·(L − soglia), 0, range)` dB con
  ginocchio quadratico di 6 dB.
- Freeze: ingresso sfumato, filtri e saturazione bypassati, guadagno d'anello 1 − 10⁻⁶.
- **Stabilità**: filtri one-pole e diffusore con |H| ≤ 1, saturazione con pendenza ≤ 1, matrice di
  cross-feed `fb [[1−k, k], [k, 1−k]]` di norma spettrale `fb`: con `fb < 1` l'anello è una contrazione.
  Il parametro è limitato a 0,98; con un feedback EQ che amplifica, a 0,98 diviso il guadagno massimo del percorso.
- **Stabilità durante un cambio** (`LoopGain`, v0.6). Mentre il feedback EQ sfuma da A a B il percorso è `(1 − x) A + x B` e amplifica al più
  `(1 − x) P_A + x P_B`. Con i guadagni `g_A ≤ 0,98/P_A` e `g_B ≤ 0,98/P_B` che i due stati ammettono, la dissolvenza **armonica**
  `1/g = (1 − x)/g_A + x/g_B` dà `g ((1 − x) P_A + x P_B) ≤ 0,98` a ogni campione, per qualunque durata e con una modulazione che non si ferma mai. Mentre
  un taglio si sposta vale il massimo dell'EQ da solo, raggiunto allo stesso modo quattro volte più in fretta del taglio (20 ms): il prodotto resta sotto 1
  in tutte le 40 combinazioni provate di banda, guadagno e taglio. A riposo il guadagno è `min(feedback, 0,98/P)`, bit per bit. L'ingresso e l'uscita dal *Freeze* sono una media pesata fra due percorsi che non amplificano. Fino alla v0.5 guadagno
  ed EQ seguivano ognuno la propria curva e il loro prodotto poteva superare 1. Test: EQ acceso di colpo, banda mossa da un'onda quadra e da una
  sinusoide (±24 dB, fino a 6 Hz), tagli e *Freeze* alternati ogni 100 ms, feedback 0,98, anelli di 10 e 150 ms. Il minore di due curve avrebbe uno
  spigolo dove si incrociano (−65 dB): questa forma non ne ha (test: sotto −96 dB).

### 3.2 Leggi di cambio del tempo

| Modo | Cosa fa la testina di lettura |
|---|---|
| Crossfade | una seconda testina entra al nuovo tempo in 40 ms, lungo `softStep` dalla v0.6: pulito, nessun cambio di pitch |
| Glide | scorre in circa 150 ms, criticamente smorzato dalla v0.6 (prima partiva a velocità piena): curva di pitch proporzionale al salto |
| Tape | ha inerzia e un limite di velocità: `v* = clamp((T − p)/4τ, −1, 0,5)`, `v → v*` con τ = 40 ms. Le due costanti rendono l'avvicinamento criticamente smorzato (nessuna sovraelongazione) e la velocità limitata piega il pitch di un'ottava al massimo |
| Jump | salta, con una dissolvenza di 3 ms |
| Hold | le ripetizioni tengono il loro tempo finché il controllo resta fermo 150 ms **e** una ripetizione finisce; poi una dissolvenza di 15 ms |

Il test legge la traiettoria della testina usando una rampa come ingresso (uscita = n − ritardo(n)).

### 3.3 Delay al contrario (`ReverseChunks`)

L'uscita suona all'indietro, a pezzi lunghi quanto il tempo di delay, ciò che entra nelle linee; l'anello
continua a girare in avanti, quindi *ogni* ripetizione si sente rovesciata. **Tre memorie separate** si
alternano, un pezzo ciascuna: una registra, una suona, una finisce la dissolvenza. Ogni pezzo è
registrato con un'introduzione di F = min(L/4, 30 ms) campioni, che è ciò che il pezzo uscente suona
mentre entra il successivo, con guadagni sin/cos: ogni campione d'ingresso è riprodotto con energia
sin² + cos² = 1 (nella v0.6 l'angolo segue `softStep`: finestre senza spigoli). Norma dell'operatore ≤ √2, usata dall'analisi di stabilità del grafo. Una lunghezza nuova
vale dal pezzo successivo: cambiare tempo non produce mai click. Quando *Reverse* si accende parte un pezzo lungo quanto il tempo di quel momento.

La struttura a memorie separate è una scelta (US 9,899,013 rivendica segmenti avanti e indietro
sovrapposti nello stesso buffer; vedi [RESEARCH.md](RESEARCH.md), addendum v0.4).

### 3.4 Ripetizioni intonate (*Repeat Pitch*, v0.5)

Il traspositore passivo dello shimmer ([FDN_THEORY.md](FDN_THEORY.md) §10, grano di 60 ms) prende il posto della lettura:

    r'_c = P( read_c(τ_c − g/2) ),   g = grano

sia in uscita sia nel percorso di feedback, quindi la prima ripetizione è trasposta una volta, la seconda due… Legge la linea
in anticipo del proprio ritardo medio (30 ms): le ripetizioni restano **a tempo** per tempi oltre 30 ms (test: centro
dell'energia entro 20 ms). `‖P‖ ≤ 1`: l'anello resta una contrazione con qualunque intervallo (test: −24…+24 semitoni a
feedback 0,98). Sotto i 30 ms le ripetizioni distano 30 ms. Con *Reverse* anche ciò che suona all'indietro è trasposto, con voci
proprie, e arriva 30 ms più tardi: ciò che servirebbe in anticipo non è ancora stato registrato. Un intervallo nuovo entra con una
dissolvenza di 30 ms; quelli che arrivano intanto aspettano la fine (l'ultimo vince), perché attraverso l'unisono le testine leggono in
altri punti: senza attesa un controllo mosso in fretta, o un LFO, lasciava −5…−20 dB sopra i 6 kHz, ora meno di −60. Le testine
ripartono sempre dalla stessa fase: due rendering sono uguali. Durante il *Freeze* l'anello
ricircola la lettura **non** trasposta, altrimenti la coda tenuta salirebbe fino a spegnersi. I tap del Multi-Tap tengono
l'intonazione. A 0 semitoni il percorso è quello di prima, campione per campione.

## 4. Ping-pong

Anello di K stadi (2–4) con guadagno `fb` per salto: `u_k = fb F_k(r_{k−1}) + i_k`. Un giro completo ha
guadagno `fb^K < 1`: stabile per costruzione. Ingresso: mono a sinistra, mono a destra o stereo.
Asimmetria dei tempi pari/dispari, larghezza, filtri, diffusione, modulazione, freeze.
**Compatibilità mono**: la legge di pan sfuma da potenza costante (cos/sin) a lineare
((1−p)/2, (1+p)/2), la cui somma L+R è uguale per ogni posizione: le ripetizioni mantengono i livelli
relativi in mono (test). Nessuna inversione di polarità. Il limite del feedback durante i cambi è quello del delay (§3). Le testine restano dove sono
finché il tempo chiesto dista mezzo campione, poi passano con una dissolvenza: un tempo che si muove piano non produce gradini (v0.6).

## 5. Chorus

V voci (1–8): `τ_v = D + S (v/(V−1) − 1/2) + depth·m_v(n)`, con fasi distribuite uniformemente,
frequenze leggermente stonate (±3,5 % per voce) e una componente casuale liscia con seme. Le voci
leggono alternativamente le linee sinistra e destra, sono panoramicate a potenza costante e sommate con
`1/√V`. Il feedback riporta la **media semplice** delle voci in entrambe le linee: una media di percorsi
con |H| ≤ 1 ha |H| ≤ 1, quindi il guadagno d'anello è ≤ |fb| < 1 per qualunque numero di voci. (Una
prima versione riportava la somma panoramicata: con 8 voci a bassa frequenza vale circa 2, cioè un
anello di 1,4 a fb = 0,7 — trovato con l'analisi dei bound e corretto prima del rilascio; test di
regressione dedicato.)

### 5.1 Il chorus delle scatole classiche (*Classic*, v0.7)

*Chorus Mode* sceglie fra **Ensemble** (quello di sopra, com'era, al bit) e **Classic**:

    y_c = 1/√V Σ_v x_c (t − D − S pos_v − depth · m (rate t + v/V + c · fase)) ,     c = 0 sinistra, 1 destra .

Un solo LFO per tutte le voci, una velocità sola, le stesse voci sui due lati e la destra avanti di *Chorus Phase* (0–180°, di serie 90°): un'immagine che si ripete sempre uguale, come nei chorus a
bucket brigade. Al più quattro voci per lato. Con *Low Depth* al 100 % legge linee a banda intera, senza la rotazione di fase del crossover: è la forma esatta che [Prendi lo spazio](SPACE.md)
sa riconoscere su una registrazione. I due modi hanno voci separate: cambiando modo l'uno sfuma nell'altro. Una voce che si aggiunge prende la velocità che le altre hanno in quel momento, anche a metà di un
cambio: tutte restano in passo.

Dopo un reset ogni LFO a caso ricomincia dalla stessa serie: due rendering dello stesso brano sono identici.

## 6. Flanger

Filtro a pettine con ritardo modulato (0,1–10 ms):
- **classico** `y = x + mix·x(t − τ)`: notch a `(2k+1)/(2τ)` per mix > 0 (verificato: 500 e 1500 Hz a
  τ = 1 ms, picchi +6,02 dB a 1 kHz);
- **through-zero** `y = x(t − D0) + mix·x(t − τ)` con τ che attraversa D0: a τ = D0 e mix = −1 la
  cancellazione è completa (test: < 10⁻¹²). L'uscita di questo nodo è in ritardo di D0 (≤ 10 ms)
  rispetto al suo ingresso: è un ritardo interno al percorso wet del grafo, non latenza del plug-in.
  Se il segnale dry resta attivo, la somma dry + uscita TZF produce un pettine fisso a D0: per un uso
  "insert" del TZF conviene Dry al minimo e la mandata Input → Flanger → Out al massimo.
- feedback con polarità (±0,95): raggio dei poli `|fb|^(1/τ) < 1`.

Differenze rispetto agli effetti vicini: il chorus lavora tra 5 e 30 ms dove si sente lo spostamento di
pitch; il flanger sotto ~10 ms dove si sentono i notch armonici; un phaser (non implementato) usa
allpass con notch non armonici.

## 7. Cambi di parametro senza click

**v0.6.** Tutti i nodi usano le transizioni di [ARCHITECTURE.md](ARCHITECTURE.md) §2.8. Chorus e flanger: posti di lettura, voci, pan e profondità
arrivano con curve a derivata continua, la dissolvenza degli LFO è quella del §2; delay e ping-pong: livelli, incroci, prese e interruttori con
`SoftSwitch` e `softStep`. Il salto peggiore di questi nodi con un tono di 1 kHz è a −95,8 dB (v0.5: −60). Quanto segue descrive le leggi
comuni.

Dalla v0.4 nessun controllo di questi nodi fa saltare il segnale (misure in [VALIDATION.md](VALIDATION.md) §9):

- **ritardi di chorus e flanger**: a ogni cambio (ritardo, spread, forma e fase degli LFO, casualità, numero
  di voci) ogni lettura resta dov'era e la distanza dalla nuova posizione si estingue con costante di 50 ms;
- **voci e pan del chorus**, modo e *Mod Low Depth* del flanger: dissolvenza (20–30 ms). Nella media di
  feedback del chorus i pesi delle voci sommano a 1 in ogni istante, quindi il limite di stabilità vale
  anche durante il cambio;
- **taglio della Modulation EQ** (`GlidingSplit`, v0.5): la frequenza arriva in circa 60 ms, campione per campione, con due
  livellamenti in serie sul suo logaritmo; fino alla v0.4 saltava (−35 dB sopra 6 kHz con un tono di 1 kHz fra 300 Hz e 2 kHz);
- **delay**: profondità di wow e flutter, modo mono, prese e drive sfumano. La diffusione a zero esce del
  tutto dal percorso (con g = 0 gli allpass ritarderebbero ancora);
- **ping-pong**: pan e pesi d'ingresso sfumano; l'anello si allunga e si accorcia con una dissolvenza e uno
  stadio che entra parte vuoto (nella v0.3 ripeteva audio rimasto nella sua linea).

I tempi di delay e ping-pong seguono le leggi del §3.2.

## 8. Matrice di modulazione (v0.5)

Codice: `ModSources.h`, `ZygoteReverbProcessor::applyModulation`, `ModulationPanel`.

**Sorgenti.** Due LFO (sinusoide, triangolo, dente di sega su e giù, quadra, random liscio, sample & hold) a frequenza libera
0,01–20 Hz o in divisioni di nota; con l'host in riproduzione la fase è la **posizione in battute**, quindi un bounce ripete
esattamente. L'inviluppo dell'ingresso va da 0 a −60 dBFS a 1 a 0 dBFS, con attacco e rilascio.

**Slot.** Sei: sorgente, bersaglio, quantità q in −100…+100 %. Il valore normalizzato n del bersaglio diventa
`clamp(n + q·s, 0, 1)` lungo il **suo** intervallo (con la sua curva), una volta per blocco dell'host; i livellamenti del
motore rendono il movimento continuo. Il controllo sullo schermo non si muove. Gli slot si sommano.

**Bersagli.** Ogni controllo continuo o intero, comprese le bande degli EQ parametrici, i cursori dei grafici e le 72 mandate,
tranne i 17 da cui si costruisce un'IR (inizio, lunghezza, split, morphing, molla, piastra, stanza): una risposta si calcola fuori
dal thread audio e non può cambiare a ogni blocco. L'elenco numerato è in [PARAMETERS.md](PARAMETERS.md). La lista cresce solo in fondo, quindi i numeri salvati restano validi. Il
bersaglio è una regolazione, non una corsia d'automazione.

**A/B Morph.** L'ordine è valori dell'host → MIDI → morphing → matrice. Se un bersaglio è *A/B Morph* la sorgente ha un blocco di
ritardo: la matrice può così muovere un'intera regolazione verso l'altro slot.

**Dal controllo.** Tasto destro su un controllo → *Modulate with* → una sorgente: prende il primo slot libero al 25 %, in un solo
passo di annulla. Gli slot che già muovono il controllo si spengono dallo stesso menu.

