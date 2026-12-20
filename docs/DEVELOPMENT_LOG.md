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
