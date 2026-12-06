# Aether AI — Universal VST3 Sub-Host & Controller

Plugin **VST3 Sub-Host** berbasis **C++ / JUCE 8** yang memungkinkan kamu memuat hingga **4 plugin VST3 pihak ketiga secara seri** (seperti FabFilter Pro-Q 3, Waves CLA-76, ValhallaVintageVerb, TDR Nova, dll.) maupun menghubungkan efek bawaan DAW lewat **MIDI CC Bridge**, lalu mengatur **semua plugin sekaligus hanya dengan 1 prompt AI** — terisolasi secara penuh hanya di channel mixer tempat plugin ini dipasang.

## Fitur Utama
1. **Kontrol Semua VST3 Pihak Ketiga dalam 1 Prompt:** AI membaca daftar parameter asli (`getParameters()`) dari seluruh VST3 yang dimuat di Slot 1–4 dan menggeser seluruh knob secara harmonis dalam satu kali klik.
2. **Isolasi Per-Channel Mixer (*Channel Sandbox*):** Setiap instansi plugin memiliki rantai DSP dan state sendiri per insert channel DAW, sehingga tidak memengaruhi channel mixer lainnya.
3. **Mendukung Cloud Gemini API & Local LLM Offline:** Bisa memakai **Google Gemini (`gemini-2.5-flash`)** maupun server AI lokal offline seperti **LM Studio** atau **Ollama** (`http://localhost:1234/v1/chat/completions`).
4. **Audio-Aware Context:** Membaca sinyal input RMS & Peak (dB) secara *real-time* agar AI menyesuaikan threshold dan gain secara akurat.
5. **Auto-Compile via GitHub Actions:** Setiap push ke branch `main` otomatis membangun file `Aether AI Host.vst3` untuk Windows dan macOS.

## Cara Instalasi Hasil Build `.vst3`
1. Buka tab **Actions** di repository GitHub kamu setelah melakukan push.
2. Klik workflow **Build Aether AI VST3 Sub-Host** yang selesai, lalu unduh artifact **Aether-AI-Host-Windows-VST3**.
3. Ekstrak folder `Aether AI Host.vst3` ke:
   `C:\Program Files\Common Files\VST3\`
4. Buka DAW (Studio One, FL Studio, Reaper, Ableton), lakukan *Rescan Plugins*, dan muat **Aether AI Host** di channel mixer yang diinginkan.
