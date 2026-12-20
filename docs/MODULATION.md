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

## 2. LFO

Forme: sinusoide, triangolo, dente di sega, random liscio (bersagli casuali interpolati con il coseno,
uno per ciclo), sample & hold. Le forme discontinue passano un one-pole di 2 ms (un gradino nella
modulazione del ritardo è un gradino di pitch, cioè un click). I generatori casuali sono xoshiro128**
con seme: stesso seme, stesso movimento (preset riproducibili). Variazione di pitch di una lettura
modulata: `Δf/f = −dτ/dt`.

## 3. Delay

Per canale `c`:

    r_c = read_c(τ_c + wow + flutter)                 lettura Hermite
    f_c = sat( HP( LP( D_c(r_c) ) ) )                 percorso di feedback (D = diffusore allpass)
    w_c = x_c g_in + fb ((1 − k) f_c + k f_c')        k = cross-feedback
    y_c = r_c (1 − duck) + tap

- Modalità: stereo, mono, multi-tap (4 tap ritmici a 1/4, 1/2, 3/4, 3/2 del tempo, con livello e pan a
  potenza costante; i tap non rientrano nel feedback).
- Sincronizzazione: divisioni da 1/64 a 2/1, puntate e terzinate, dal tempo dell'host.
- Cambi di tempo: **crossfade** (seconda testina di lettura, 40 ms, nessun cambio di pitch) o **glide**
  (la posizione di lettura scorre, curva di pitch tipo nastro).
- Saturazione: `tanh(k x)/k` con `k = 1 + 4·drive` — pendenza unitaria nell'origine e ≤ 1 ovunque.
- Ducking: inviluppo di picco dell'ingresso, riduzione `clamp((range/12)·(L − soglia), 0, range)` dB con
  ginocchio quadratico di 6 dB.
- Freeze: ingresso sfumato, filtri e saturazione bypassati, guadagno d'anello 1 − 10⁻⁶.
- **Stabilità**: filtri one-pole e diffusore con |H| ≤ 1, saturazione con pendenza ≤ 1, matrice di
  cross-feed `fb [[1−k, k], [k, 1−k]]` di norma spettrale `fb`: con `fb < 1` l'anello è una contrazione.
  Il parametro è limitato a 0,98.

## 4. Ping-pong

Anello di K stadi (2–4) con guadagno `fb` per salto: `u_k = fb F_k(r_{k−1}) + i_k`. Un giro completo ha
guadagno `fb^K < 1`: stabile per costruzione. Ingresso: mono a sinistra, mono a destra o stereo.
Asimmetria dei tempi pari/dispari, larghezza, filtri, diffusione, modulazione, freeze.
**Compatibilità mono**: la legge di pan sfuma da potenza costante (cos/sin) a lineare
((1−p)/2, (1+p)/2), la cui somma L+R è uguale per ogni posizione: le ripetizioni mantengono i livelli
relativi in mono (test). Nessuna inversione di polarità.

## 5. Chorus

V voci (1–8): `τ_v = D + S (v/(V−1) − 1/2) + depth·m_v(n)`, con fasi distribuite uniformemente,
frequenze leggermente stonate (±3,5 % per voce) e una componente casuale liscia con seme. Le voci
leggono alternativamente le linee sinistra e destra, sono panoramicate a potenza costante e sommate con
`1/√V`. Il feedback riporta la **media semplice** delle voci in entrambe le linee: una media di percorsi
con |H| ≤ 1 ha |H| ≤ 1, quindi il guadagno d'anello è ≤ |fb| < 1 per qualunque numero di voci. (Una
prima versione riportava la somma panoramicata: con 8 voci a bassa frequenza vale circa 2, cioè un
anello di 1,4 a fb = 0,7 — trovato con l'analisi dei bound e corretto prima del rilascio; test di
regressione dedicato.)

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
