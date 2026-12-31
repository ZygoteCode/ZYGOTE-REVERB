# ZYGOTE REVERB — Modello matematico

Ogni blocco del motore con la sua definizione matematica, nella forma in cui è implementato. I numeri
di sezione sono citati nei commenti del codice. Notazione: `fs` frequenza di campionamento, `n` indice
del campione, `z⁻¹` ritardo di un campione.

## 0. Convenzioni numeriche

- Stato ricorsivo (filtri, reti di feedback, smoother) in `double`; buffer audio scambiati con l'host
  in `float`; linee di ritardo lunghe degli effetti in `float` (memoria), linee dell'FDN in `double`.
- Livelli: `L = 10 log10(max(e, 1e-12))` per potenze, `L = 20 log10(max(|a|, 1e-6))` per ampiezze
  (pavimento −120 dB).
- Ingressi non finiti (NaN, ∞) sostituiti da 0 prima di entrare negli stati ricorsivi.
- Smoother esponenziale: `a = exp(−1/(τ fs))`, `y[n] = u + a (y[n−1] − u)`; atterra esattamente sul
  target sotto 1e−9 (trasparenza bit-esatta quando un parametro torna al valore "spento").
- Smoother lineare: raggiunge il target esattamente dopo N passi (transizioni di durata limitata).

## 1. Guadagno di ricircolo per un T60 (Jot & Chaigne 1991)

Un percorso ricircolante di `m` campioni decade di 60 dB in `T60` secondi se il suo guadagno per
passaggio è

    g(m, T60) = 10^(−3 m / (fs T60))        ⇔   20 log10 g = −60 m / (fs T60)  dB.

Poiché l'attenuazione è proporzionale a `m`, ogni percorso — qualunque sequenza di linee attraversi —
perde 60 dB in `T60` secondi: tutti i modi decadono alla stessa velocità.

## 2. Ritardo frazionario

Con ritardo `d = i + f` (`0 ≤ f < 1`) e `x[k]` il campione di `k` push fa:

- lineare: `y = (1 − f) x[i] + f x[i+1]` — errore su sinusoide ≈ f(1−f) ω²/2;
- Hermite cubica (forma Catmull-Rom), `d ≥ 1`:
  `c1 = (x[i+1] − x[i−1])/2`, `c2 = x[i−1] − 2,5 x[i] + 2 x[i+1] − x[i+2]/2`,
  `c3 = (x[i+2] − x[i−1])/2 + 1,5 (x[i] − x[i+1])`, `y = ((c3 f + c2) f + c1) f + x[i]`;
- Lagrange di 3° ordine (4 punti), `d ≥ 1`.

Hermite e Lagrange non hanno stato e non amplificano nessuna frequenza (|H| ≤ 1): sono sicuri dentro i
cicli di feedback. Sono usati per tutte le letture modulate (FDN, delay, chorus, flanger). L'errore
d'interpolazione segue l'ordine atteso (test: lineare < 3·10⁻³, cubici < 10⁻⁴ su 1 kHz a 48 kHz).

## 3. Filtri

- **Biquad** (TDF-II trasposta, double): progetti dell'"Audio EQ Cookbook" di R. Bristow-Johnson
  (trasformata bilineare con pre-warping), `w0 = 2π f0/fs`, `α = sin w0 /(2Q)`, `A = 10^(G/40)`.
  Tipi: passa-basso, passa-alto, passa-banda a 0 dB, notch, passa-tutto, campana, shelf basso e alto.
  Stabilità verificata con le condizioni di Jury (`|a2| < 1`, `|a1| < 1 + a2`) su griglie di parametri.
- **SVF trapezoidale** (TPT, Simper/Zavalishin): `g = tan(π f/fs)`, `k = 1/Q`, identità esatta
  `lp + k·bp + hp = x`; usato dove i coefficienti cambiano a ogni campione.
- **One-pole TPT**: `G = g/(1+g)`, `lp + hp = x`; usato nei percorsi di feedback (|H| ≤ 1).

## 4. Coda tessuta (v0.7) — vedi [WEAVE_THEORY.md](WEAVE_THEORY.md)

    x = L + iR,   y = x * c,   c = c₁ + i c₂                              una sola sequenza complessa, disegnata
    X_k ← a_k X_k ,   a_k = 10^(−3B / (fs T60(f_k)))                      memoria di spettri che decade a ogni passo B
    Y = Σ_p X^(n−p) (e_k C_p + s_k D_p)                                    72 partizioni; e, s: media e pendenza di e^(−xv), x = −ln a_k
    U(ω,t) = Π R(45°) diag(e^(−iωd(t)), e^(+iωd(t)))                       movimento: unitario a ogni istante

## 4a. Anello di strati passa-tutto (v0.6, *Classic 0.6*) — vedi [RING_THEORY.md](RING_THEORY.md)

    y_i[n] = H_i( x_i[n − m_i(n)] )                                       ritardo, filtro della linea
    z_i[n] = g_i y_i[n] + t_i a_i(v_i[n − q_i])                           passa-tutto a traliccio, t_i² = 1 − g_i²
    v_i[n] = t_i y_i[n] − g_i a_i(v_i[n − q_i])
    x_{2k+2}, x_{2k+3} = (z_{2k} ± z_{2k+1}) / √2                         due corsie; l'ultimo strato alimenta il primo

Perdita di uno strato: `20 log10 (|H_i| · |a_i|) = −60 (m_i + q_i) / (fs T60(f))` dB, con `a_i` (guadagno e biquad) che toglie la quota di `q_i` e
`H_i` il resto, mai negativo. Residuo di un modo: `1/τ`, con `τ` il ritardo di gruppo di un giro intero. Limite del guadagno: `Λ = Π σ_k`,
`σ_k = max |H_i| (|a_i| + g_i) / (1 + |a_i| g_i)`, ingresso amplificato al più di `1/(1 − Λ)`.

Transizioni: `softStep(t) = t⁴ (35 − 84 t + 70 t² − 20 t³)`; livellamento `(1 − a)⁴ / (1 − a z⁻¹)⁴` con `a = e^{−4/(τ fs)}`.

## 4b. Rete a ritardi retroazionati (FDN, motori *Classic*) — vedi [FDN_THEORY.md](FDN_THEORY.md)

    s[n]  = A y[n] + b_L x_L[n] + b_R x_R[n]          A ortogonale (Hadamard o Householder)
    d_i[n] = s_i[n − m_i(n)]                           letture Hermite, m_i(n) = m_i + D·LFO_i(n)
    y_i[n] = H_i(d_i)[n],   H_i = g_i · LS_i · HS_i    filtro di attenuazione della linea i
    out_L = c_Lᵀ y,   out_R = c_Rᵀ y                   c_L ⟂ c_R (righe di Hadamard)

con `g_i = g(m_i, T60_mid)`, shelf basso a `f_lo` di guadagno DC
`−60 m_i/fs·(1/T60_low − 1/T60_mid)` dB e shelf alto a `f_hi` di guadagno a Nyquist
`−60 m_i/fs·(1/T60_high − 1/T60_mid)` dB. Lunghezze `m_i`: numeri primi distribuiti geometricamente
tra il minimo e il massimo del modello.

## 5. Diffusione allpass

`H_k(z) = (−g + z^{−M_k}) / (1 − g z^{−M_k})`, |H_k| = 1 per |g| < 1; implementata come
`v = x + g v[n−M]`, `y = −g v + v[n−M]`. Una cascata moltiplica la densità d'eco lasciando piatta la
risposta in modulo: l'energia della risposta all'impulso vale esattamente 1 (test).

## 6. Riflessioni iniziali — metodo delle sorgenti immagine (Allen & Berkley 1979)

Stanza rettangolare `Lx × Ly × Lz`, sorgente `s`, due ricevitori omnidirezionali distanziati `Δ`
lungo x. Per ogni asse le immagini sono `(1 − 2u) s + 2 n L` con `u ∈ {0,1}`, `n ∈ ℤ`, e colpi di parete
`|2n − u|`; l'ordine è la somma sui tre assi. Per ogni immagine e ricevitore:

    t = (|immagine − ricevitore| − d_diretto) / c,      g = β^ordine · d_diretto / |immagine − ricevitore|

(`c = 343 m/s`, `β = √(1 − α)` coefficiente di riflessione). Si conservano le riflessioni entro la
finestra (2 t_mp50, ≤ 150 ms), al massimo 96 per canale (le più forti). Ogni gruppo d'ordine passa un
passa-basso del primo ordine: `f_c = f_d, 0,6 f_d, 0,35 f_d` per gli ordini 1, 2, ≥3.

## 7. Delay, ping-pong, chorus, flanger — vedi [MODULATION.md](MODULATION.md)

## 8. Grafo ZUEIM — vedi [ROUTING.md](ROUTING.md)

Ingresso del nodo `j` al campione `n`:

    u_j[n] = s_in,j x[n] + Σ_{i<j} s_ij y_i[n] + g_guard Σ_{i>j} s_ij y_i[n−1]

e bus wet `w[n] = Σ_i s_i,out y_i[n]`.

## 9. Ricostruzione d'uscita

- EQ wet: passa-alto e passa-basso del 2° ordine (Butterworth, Q = 1/√2), esclusi agli estremi
  (20 Hz / 20 kHz) per trasparenza esatta.
- Larghezza Mid/Side: `M = (L+R)/2`, `S = W·(L−R)/2`, `L' = M + S`, `R' = M − S` — la somma mono
  `L' + R' = 2M` non dipende da `W` (nessuna inversione di polarità per allargare).
- Uscita: `y = G_out (G_dry x + G_wet w')`, poi la protezione d'uscita (sezione 10).

## 10. Sicurezza

- **Cycle Guard**: potenza `P` (one-pole 50 ms) del massimo tra la potenza degli archi di ritorno e
  quella delle uscite dei nodi che stanno su un ciclo; se `√(P/2) > 3,98` (+12 dBFS) il guadagno degli
  archi di ritorno scende verso `3,98/√(P/2)` (attacco 5 ms, rilascio 500 ms). Inattivo (guadagno 1)
  sotto la soglia.
- **Protezione d'uscita**: sopra +6 dBFS di picco riduzione di guadagno (attacco 0,5 ms, rilascio
  150 ms), più un tetto rigido a +12 dBFS. Inattiva (guadagno esattamente 1) sotto la soglia.

Entrambe sono riportate nell'interfaccia (stato e dB di riduzione): non sono limitatori nascosti.
