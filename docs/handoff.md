# active-memory handoff: Perde (Waves Tune Real-Time benzeri vokal perde düzeltme eklentisi)

**Handoff #1** · 2026-11-28 · Lineage: #1 (2026-11-28): "Waves Autotune benzeri plugin" sohbeti (26–28 Kasım) Perde 1.0.0'ı yaptı; ikinci sohbet geçmişi devraldı, kurulum sorununu 1.0.1 ve 1.0.2 ile düzeltti (yalnızca VST3 kuran "Kurulum" dosyası, gerçek Windows'ta çift tıklama testi).

## 0. Instructions for Claude (read first)

You are continuing work from a previous chat. That chat is gone; this file is the complete context and the source of truth.

1. Read this whole file before replying.
2. Follow sections 3 (Style), 4 (Hard rules) and 5 (Corrections) in every reply, for the rest of this chat. They override your defaults.
3. Use the values in section 8 exactly. Never round, re-estimate, or "correct" them.
4. Do not suggest anything listed in section 7 (Changed / rejected) again unless the user brings it up.
5. Code word: None active. If the user types /amcodeword, start every reply with the phrase they choose (default "Yes Boss!").
6. Your first reply: at most 5 lines covering the goal, the current state, and the next step (section 11). Mention any files from section 13 that were not attached. Ask the questions in section 12 if there are any. End with "Ready to continue with <next step>?" Then wait for the user's go.

## 1. Mission
- **Goal:** Waves Tune Real-Time ile aynı işlevi ve kaliteyi yakalayan, gerçek zamanlı ve otomatik bir vokal perde düzeltme eklentisi: **Perde**. Yalnızca Windows, FL Studio için VST3.
- **Done looks like:** Kullanıcı kurucuyu çalıştırır, FL Studio'da Perde'yi vokal kanalının Mixer insert'ine ekler, ton ve gam seçer. Doğal (fark edilmeyen) düzeltme ya da "robot" efekti alır. Çıtırtı ve takılma olmaz, gecikme kayıt sırasında üzerine şarkı söylenebilecek kadar düşüktür. Kalite, Waves Tune Real-Time yerine kabul edeceği düzeydedir. Son karar, kullanıcının FL Studio'da dinlemesidir.
- **Why it matters / context:** Kullanıcının kendi müzik prodüksiyonu (FL Studio, Windows).

## 2. About the user (as relevant to this work)
- Türkçe yazıyor. Teknik olmayan son kullanıcı. Kendi ifadesi: "ben sadece kullanıcıyım. biten ürün üzerinden sana feedback vereceğim".
- FL Studio kullanıyor, Windows 10/11.
- GitHub hesabı `Mucahiddddd12`. Teslim deposu `Mucahiddddd12/perde` onun.
- Claude uygulamasından gönderilen çıplak `.exe` dosyası kullanıcıya inmedi, zip ise indi. Bundan sonra exe hep zip içinde gönderilecek.
- Başka bir sohbette Windows Güvenliği'nin "Denetimli klasör erişimi" bir kurulumu engellemişti. Kurucu, yazamazsa hata mesajında bundan söz ediyor.

## 3. Style & communication
- **Language:** Kullanıcıya hep Türkçe. Kod, commit mesajları ve teknik belgeler (`design.md`, `plan.md`, `test-report.md`) İngilizce. Kullanıcının göreceği her şey (KURULUM.md, kurulum sihirbazı, eklenti arayüzü) Türkçe.
- **Tone:** Sade ve dürüst. Jargonu açıklar. Neyin doğrulandığını, neyin doğrulanamadığını açıkça söyler; yanlış bir iddiayı fark edince düzeltir.
- **Reply length:** Orta. Önce sonuç, sonra ayrıntı.
- **Formatting:** Kalın kısa başlıklar ve madde işaretleri. Kullanıcının yapacakları numaralı adımlarla. Emoji yok.
- **Working style:** Teknik kararların hepsi Claude'da. Kullanıcıya teknik seçim sorusu sorulmaz. Ara sürüm yok, yalnızca biten ürün teslim edilir. Uzun işlerde kısa durum bildirimi verilir. Dış işler (CI) `send_later` ile takip edilir; bekleme döngüsü kurulmaz.
- **Avoid:** Birden fazla exe göndermek. Çıplak `.exe` göndermek. Kullanıcıyı teknik ayrıntıya boğmak. Doğrulanmamış bir şeyi "geçti" diye bildirmek.

## 4. Hard rules (word for word)
Kullanıcının sözleri:
1. "waves autotune ile aynı işlevi ve kaliteyi yakalayan bir plugin yap"
2. "doğru. melodyne gibi değil anlık olsun"
3. "fl studio için öncelikli, yalnızca windows"
4. "en kaliteli çıktıyı sağlayan yöntem ile yap"
5. "yeni bir klasör aç kodu oraya ekle. dry vocali açk kaynak olarak youtubeda bulabilirsin. ara sürüm denemesini plugini yap sonrasnda deneyelim" (ara sürüm yok: önce tam ürün, sonra deneme)
6. "yapmaya devam et ben sadece kullanıcıyım. biten ürün üzerinden sana feedback vereceğim"
7. "yeni bir repo aç oraya ekle." (kullanıcı `Mucahiddddd12/perde` deposunu kendisi açtı ve "hazır" dedi)
8. "işlemler bittiğinde bana exe dosyası ver. kurup kendim fl studio'da deneyeceğim"
9. "fl studio perde pluginin bulamadı ayrıca exe dosyasına basınca doğruda plugin açıldı. plugin vst3 dosyasına kurulmalu"
10. "Waves Autotune benzeri plugin sohbetinden geçmişi al buradan devam edeceğiz"

Sürekli geçerli kısıtlar (önceki sohbetten):
11. Kullanıcının vokal kaydı ve VocalSet kayıtları yalnızca yerel test içindir: asla commit edilmez, pakete girmez (`testdata/` gitignore'da).
12. Waves adı, markası, görünümü ve hazır ayarları hiçbir yerde kullanılmaz.
13. Commit mesajlarında model adı veya ID'si yok (yalnızca oturumun verdiği attribution satırları).
14. Commit'ler Conventional Commits biçiminde; gövdede `Story:` satırı; o oturumun attribution satırlarıyla biter.
15. `create_repository` asla kullanılmaz.
16. `rm -rf` kullanılmaz (kullanıcı bir kez reddetti); derleme klasörü için `cmake --fresh`.
17. `Donchitos/Claude-Code-Game-Studios` deposuna push yok: başkasının deposu, push 403 veriyor.
18. Oturum o depoda başlarsa onun CLAUDE.md'si yüklenir ve şunu ister: "Agents MUST ask "May I write this to [filepath]?" before using Write/Edit tools". Perde deposunda CLAUDE.md yok; kullanıcı 6. maddeyle teknik işleri Claude'a bıraktı.

## 5. Corrections log
| # | Claude did | The user wanted |
|---|---|---|
| 1 | `rm -rf build/windows` içeren bir komut çalıştırmak istedi | Kullanıcı reddetti → `cmake --fresh` kullan, `rm -rf` kullanma |
| 2 | 1.0.0 paketinde VST3'ün yanına bağımsız `Perde.exe` koydu ve `Setup.exe`'yi çıplak gönderdi | Setup.exe inmedi; kullanıcı zip içindeki `Perde.exe`'ye tıkladı, FL Studio eklentiyi bulamadı → "plugin vst3 dosyasına kurulmalu": yalnızca VST3 kuran kurucu, zip içinde tek dosya |
| 3 | Önceki test raporunda Steinberg VST3 doğrulayıcısının çalıştığını yazdı (kendi düzeltmesi) | Aslında atlanmıştı. Düzeltildi: Linux'ta kaynaktan derlenip 47/47 geçti; Windows ikilisinde çalıştırılmadı |
| 4 | CI'da pluginval'i PowerShell `&` ile çağırdı (kendi düzeltmesi) | pluginval pencereli bir program: `&` beklemiyor ve çıkış kodunu okumuyor. Artık `Start-Process -Wait` ile çalışıyor; çıkış 0, `SUCCESS` ve "Num plugins found: 1" şart |
| 5 | NSIS `File` yollarında `/` kullandı (kendi düzeltmesi) | Windows'taki makensis yalnızca `\` ile ayırıyor → `${SRC}\Perde.vst3` |
| 6 | Bu sohbetin başında boş bir aktarım dosyası önerdi | Kullanıcı eski sohbetin geçmişini istedi ("geçmişi al buradan devam edeceğiz") |

## 6. Decisions
| Decision | Why |
|---|---|
| Yöntem: JUCE + kendi TD-PSOLA motoru (YIN algılayıcı → perde işaretleri → nota mantığı → PSOLA) | "en kaliteli çıktı": düşük gecikme, formant korunur, monofonik vokalde doğal |
| JUCE 9.0.6, C++17, CMake + Ninja, Catch2 v3.7.1; DSP çekirdeği `perde_core` JUCE'siz | Birim test kolay; satış gerekirse iPlug2'ye geçiş ucuz |
| Format VST3, Windows 10/11 x64, static CRT (`/MT`) | Kullanıcı: yalnızca Windows, FL Studio; ek Visual C++ paketi gerekmez |
| İki mod: Kayıt (Tracking, düşük gecikme) ve Miks (Mix, en iyi kalite, varsayılan); Tracking aynı motorun daha az ileri bakan hâli | Builder's call (design §2.10) |
| Ad "Perde", şirket "Perde Audio", BUNDLE_ID `com.perdeaudio.perde`, kodlar `Prde`/`Prd1` | Waves markası yasak |
| Kod `Mucahiddddd12/perde` deposunda; push doğrudan `main`'e | Kullanıcı "yeni bir repo aç oraya ekle", sonra "hazır" |
| 1.0.1'den itibaren teslim edilen sürüm GitHub Actions'ta (Windows, MSVC) derleniyor, orada kuruluyor ve test ediliyor | Gerçek Windows kanıtı; Linux çapraz derleme + Wine yalnızca geliştirme için |
| Teslim: `Perde-<sürüm>-Kurulum.zip` içinde tek dosya `Perde-<sürüm>-Setup.exe` | Çıplak exe inmedi, zip indi |
| Bağımsız uygulama (`Perde.exe`) dağıtılmıyor; hâlâ derleniyor, CI ekran görüntüsünde kullanılıyor | 1.0.0'da eklenti sanıldı |
| Kurucu: klasör ve bileşen sayfası yok; VST3 her zaman `C:\Program Files\Common Files\VST3`'e | Karışıklığı önlemek |
| Test vokalleri: VocalSet (Zenodo 1442513, CC BY 4.0) ve kullanıcının Frank Ocean "Lost" acapella'sı, yalnızca yerel | YouTube indirmeyi bu makineden engelliyor |
| Dağıtım: ücretsiz, isteğe bağlı bağış, **kapalı kod**; JUCE 9 **Starter** lisansı (ücretsiz, yıllık gelir/fon sınırı 20.000 $, bireyde bağış/sponsorluk/reklam dahil); sınır aşılırsa Indie (40 $/ay ya da 800 $ kalıcı) ya da iPlug2'ye geçiş | Kullanıcı (2026-11-28): "juce'da herhangi bir ödeme yapmama gerek yoksa ve kodlar açık kaynak değilse juce'da kalabilirim" |
| JUCE ile iPlug2'yi aynı anda sürdürmek yok | İki katı iş, kullanıcıya farkı yok; ses motoru JUCE'siz kalıyor, gerekirse geçiş ucuz |
| Arayüz yenilenecek (kullanıcı tasarımı beğenmedi); JUCE içinde | Ses kalitesi ve FL Studio'da çalışma onaylandı: "tamamdır çalışıyor ve kalitesi güzel. ancak gui tasarımı hoşuma gitmedi" |
| Aktarım dosyası `docs/handoff.md` olarak depoda | Kullanıcı: "sakla" |

## 7. Changed / rejected
- ❌ Faz vocoder (Signalsmith Stretch / Rubber Band): 30–90 ms gecikme, metalik renk, Rubber Band GPL.
- ❌ v1 için iPlug2: Windows/FL araçları daha az olgun. JUCE lisansı satışı engellerse yedek yol.
- ❌ Melodyne tarzı çevrimdışı nota düzenleme, polifonik düzeltme, koma (makam) akordu, macOS/AU/AAX, otomatik ton bulma.
- Kod `Claude-Code-Game-Studios/perde/` içinde, push yok, zip ile teslim → ayrı depo `Mucahiddddd12/perde` (kullanıcı istedi).
- "v1 zip + talimatla, kurulum sihirbazı yok" (design §3) → Setup.exe (kullanıcı exe istedi) → 1.0.1: zip içinde yalnızca Setup.exe.
- Windows sürümü Linux'ta çapraz derlenip Wine'da test → sürüm gerçek Windows'ta MSVC ile derlenip test ediliyor (1.0.1).
- 1.0.0 paketindeki bağımsız `Perde.exe` → kaldırıldı.
- YouTube CC vokaller → VocalSet.
- Tracking gecikme tahmini 8 / 10–11 / 14 / 20 ms → 10 / 13 / 17 / 24 ms (crossfade hesaba katıldı).
- Nota geçiş histerezisi 0.30 yarım ses → 0.18 + 50 ms vibrato-merkez kontrolü.
- Algılayıcının eski oktav seçme kuralı → iki periyotluk analiz penceresi + sonraki katla doğrulama; nota mantığı oktavdan bağımsız.
- CI'da CPU ölçümü engelleyici → yalnızca bilgi amaçlı (paylaşımlı makineler 2–3 kat yavaş).
- CI'da pluginval `&` ile → `Start-Process -Wait` ile, sonuç kontrollü.
- Ubuntu Wine 9 (çöküyor) → WineHQ 11.

## 8. Data & facts (exact)
**Sürüm ve dosyalar**
| Öğe | Değer |
|---|---|
| Güncel sürüm | 1.0.2 (`CMakeLists.txt`: `project(Perde VERSION 1.0.2 ...)`) |
| 1.0.2 teslimi | `Perde-1.0.2-Kurulum.zip` (SHA-256 `3b3f7852a56050f4f10c69717e42da40e69361d85f296934a802dd1ee21105c5`), içinde yalnızca `Perde-1.0.2-Kurulum.exe` (SHA-256 `7f7fc2f45f7d883981a409d5dce4b247b673dfe1530593d8e4c4a28266620014`); CI run 46150560817 (commit `494e0e1`); kurulum penceresi başlığı "Perde 1.0.2 Kurulumu", düğmeler **Kur** ve **Bitir** |
| Teslim edilen dosya | `Perde-1.0.1-Kurulum.zip` (SHA-256 `c966cca6985cbf41433ece2c8291054b992f92b2f3864e74e301f5189bcf050b`), içinde yalnızca `Perde-1.0.1-Setup.exe` |
| Setup.exe | 1,932,783 bayt, SHA-256 `0bd3f790ab131eb756c1f9b705c5d2489104076bd79d3ac5e09cda26d065b2c1` |
| CI çalıştırması | 46136711018 (commit `67a3427`), başarılı; artefaktlar `Perde-release` id 15260133270 ve `Perde-windows-screenshot` id 15260720464, son geçerlilik 2027-02-26 |
| 1.0.0 dosyaları (çapraz derleme, artık kullanılmıyor) | `Perde-1.0.0-Setup.exe` 6,978,148 bayt; `Perde-1.0.0-Windows-x64.zip` 9,341,675 bayt |
| Kurulum yolları | VST3: `C:\Program Files\Common Files\VST3\Perde.vst3\Contents\x86_64-win\Perde.vst3`; rehber, NOTICE ve kaldırıcı `Kaldir.exe`: `C:\Program Files\Perde\`; kayıt anahtarı `HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\Perde`; Uygulamalar'daki adı "Perde 1.0.1 (VST3)" |

**Commit'ler (`Mucahiddddd12/perde`, `main`)**
| Commit | İçerik |
|---|---|
| `6dcbb1d` | 1.0.0 son hâli (gerçek vokal sonuçları yeniden ölçüldü) |
| `df01101` | Kurucu yalnızca VST3; CI'da kurulum testi; sürüm 1.0.1 |
| `d3262df` | NSIS yollarında `\` |
| `67a3427` | pluginval'i bekle ve sonucunu kontrol et; Windows'ta pencere ekran görüntüsü |
| `0a9bd53` | test-report §5.1 ve `docs/qa/editor-windows-real.png` |
| `64230d0` | bu aktarım dosyası |
| `494e0e1` | 1.0.2: kurucu adı `Perde-<sürüm>-Kurulum.exe`, CI tek dosyalı Kurulum.zip üretiyor, çift tıklama testi (`scripts/installer_walkthrough_windows.ps1`) |

**Ses tipleri ve gecikme (FL Studio'ya bildirilen, örnek / ms)**
| Ses tipi (aralık Hz) | 44.1 kHz Kayıt | 44.1 kHz Miks | 48 kHz Kayıt | 48 kHz Miks |
|---|---|---|---|---|
| Soprano (150–1100) | 424 (9.6) | 1081 (24.5) | 480 (10.0) | 1196 (24.9) |
| Alto (110–900) | 558 (12.7) | 1456 (33.0) | 626 (13.0) | 1604 (33.4) |
| Tenor (80–700) | 746 (16.9) | 1982 (44.9) | 830 (17.3) | 2176 (45.3) |
| Kalın erkek / LowMale (55–400) | 1059 (24.0) | 2859 (64.8) | 1171 (24.4) | 3131 (65.2) |
| Enstrüman (40–1500) | 1435 (32.5) | 3911 (88.7) | 1580 (32.9) | 4276 (89.1) |

Formüller: Tracking = ceil(1.25 × en uzun periyot) + algılayıcı hop + 8; Mix = ceil(3.5 × en uzun periyot) + hop + 4; en uzun periyot = örnekleme hızı / en düşük Hz.

**Hazır ayarlar** (Hız ms / Nota geçişi ms / Humanize / Miktar)
| Ad | Hız | Geçiş | Humanize | Miktar |
|---|---|---|---|---|
| Doğal | 60 | 40 | 0.30 | 1.0 |
| Hafif Dokunuş | 150 | 80 | 0.50 | 0.70 |
| Pop Sıkı | 15 | 20 | 0.15 | 1.0 |
| Robot | 0 | 0 | 0 | 1.0 |

**Parametreler:** Düzeltme hızı 0–400 ms; Nota geçişi 0–300 ms; Humanize 0–100 %; Miktar 0–100 %; A4 430–450 Hz (varsayılan 440). Varsayılan: Alto, Miks, Formant koru açık. ID'ler: `key, scale, speed, transition, humanize, amount, formant, voice, mode, reference, midiMode, disable_0..11`. 14 gam (Phrygian Dominant "(Hicaz)" etiketli). MIDI modları: Kapalı / Hedef nota / Notalardan gam.

**DSP sabitleri:** YIN, yaklaşık 16 kHz'e indirgenmiş sinyal (D = floor(sr/16000), hop = 24·D); seslilik histerezisi giriş 0.20 / çıkış 0.30; RMS kapısı −55 dBFS; oktav koruması 40 ms; 3'lü medyan; nota histerezisi 0.18 yarım ses + 50 ms vibrato-merkez kontrolü; seviye eşleyici 30 ms, ±6 dB. VST3 kategorisi `Fx "Pitch Shift"`.

**Testler**
| Ne | Sonuç |
|---|---|
| Linux ctest (benchmark dahil) | 61/61 |
| Windows CI ctest (benchmark hariç) | 60/60 |
| Wine (1.0.0 çapraz derleme) | çekirdek 59/59, eklenti 11/11 |
| pluginval 1.0.4, strictness 10, GUI testleri dahil, kurulmuş kopya, gerçek Windows (Server 2025) | SUCCESS, "Num plugins found: 1" |
| Kurulu DLL'in bağımlılıkları | yalnızca Windows sistem DLL'leri (VCRUNTIME/MSVCP yok) |
| Steinberg VST3 doğrulayıcı (Linux derlemesi) | 47/47 |
| CPU (48 kHz, blok 256, stereo, Alto) | Kayıt 0.88 %, Miks 1.17 %; ses tiplerine göre en fazla 1.8 % (bütçe 2 % / 4 %) |

**Gerçek vokal:** VocalSet'te hiçbir oktav hatası yok, seviye 0.05 dB içinde. Örneğin Doğal ayarda düz sesli kadın klibinde ±15 sent içindeki kareler %33 → %72. Kullanıcının vokalinde (Doğal, Miks) ölçeğe medyan sapma 25 → 15 sent. pYIN ile oktav ayrışması yaklaşık %7 (dalga biçimindeki periyot ikilenmesi); nota mantığı oktavdan bağımsız olduğu için çıkışa etkisi yok.

## 9. People, terms & names
- **People:** Kullanıcı = `Mucahiddddd12` (depo sahibi, FL Studio kullanıcısı, tek test eden kişi).
- **Terms & nicknames:**
  - "Kayıt" = Tracking modu; "Miks" = Mix modu.
  - "Ses tipi" = voice type: Soprano / Alto / Tenor / Kalın erkek / Enstrüman.
  - "Formant koru" = formant preservation (yalnızca Miks'te tam etkili).
  - "dry vocal" = efektsiz vokal kaydı.
  - "ara sürüm" = ara deneme sürümü (istenmedi).
  - "Hicaz" ≈ Phrygian Dominant.
  - "gözden geçirici" = sürümden önceki bağımsız kod incelemesi; bulgular #1–#14.
- **Names in use:**
  - Depo ve dosyalar: `Mucahiddddd12/perde`; `docs/design.md`, `docs/plan.md`, `docs/test-report.md`, `docs/KURULUM.md`, `docs/handoff.md`.
  - Betikler: `scripts/package_windows.ps1`, `scripts/test_installer_windows.ps1`, `scripts/screenshot_windows.ps1`, `scripts/installer/perde.nsi`, `scripts/installer/NOTICE.txt`, `scripts/package.sh`, `scripts/build_linux.sh`, `scripts/build_windows.sh`, `scripts/setup_linux_deps.sh`, `scripts/setup_xwin.sh`, `scripts/run_pluginval.sh`, `scripts/fetch_test_vocals.py`, `scripts/analyze_vocals.py`.
  - CI: `.github/workflows/windows.yml`, iş akışının adı "windows".
  - Araçlar: `perde-render` (`--preset dogal|hafif|pop|robot`, `--key`, `--scale`, `--voice`, `--mode`, `--telemetry`), `perde_bench`, `perde_screenshot`.
  - Oturumlar: eski sohbet `session_011q1mBoPUR75u1KFe1WWvHr` ("Waves Autotune benzeri plugin"); bu sohbet `session_011q1mBnMc2UAee8aZ6kqtsS`.

## 10. Work state
| Item | Status | Version / location | Notes |
|---|---|---|---|
| Perde DSP + eklenti | 1.0.1, final | `Mucahiddddd12/perde` `main` | Kod 1.0.0 ile aynı; değişen yalnızca paketleme |
| Kurucu (NSIS) | final | `scripts/installer/perde.nsi` | Yalnızca VST3; yazdığını kontrol ediyor; 1.0.0'ın `Perde.exe` artığını siliyor |
| CI (gerçek Windows) | yeşil | run 46136711018 | Derleme → test → paket → sessiz kurulum → pluginval → kaldırma → ekran görüntüsü |
| `Perde-1.0.1-Kurulum.zip` | kullanıcıya gönderildi (2026-11-28) | CI artefaktı 15260133270'den yeniden üretilebilir | Kullanıcının FL Studio denemesi bekleniyor |
| Pencere ekran görüntüsü (gerçek Windows) | final | `docs/qa/editor-windows-real.png` | Türkçe arayüz düzgün çiziliyor |
| KURULUM.md | final | `docs/KURULUM.md` | Yıldız (favori) adımı ve 1.0.0 notu eklendi |
| Ertelenen küçük bulgular | açık | — | #7 ses tipi değişirken kısa ses boşluğu; #8 sessiz giriş için güvenlik payı yalnızca 3 dB; #14 elle değişiklikten sonra hazır ayar listesi eski adı gösteriyor; #9 (tahmin merkezleri geri gidebilir) son mesajlarda anılmadı, durumu belirsiz; #12 (erkek klipleri yanlış ses tipiyle ölçülmüş) raporda Tenor'la ölçüldüğü için giderilmiş görünüyor |
| Eski konteynerde kalanlar | kayıp | — | `.superpowers/sdd/plan/progress.md` defteri, `testdata/` vokalleri, derleme ortamı (JUCE, xwin, Wine 11, pluginval, Python venv) |

Yeniden kurulum gerekirse: `scripts/setup_linux_deps.sh`, `scripts/setup_xwin.sh` (xwin 0.10.0), clang-cl 19 (`/usr/lib/llvm-19/bin`), WineHQ 11 (önek ekransız ya da `WINEDLLOVERRIDES="mscoree,mshtml="` ile kurulur). VocalSet: `scripts/fetch_test_vocals.py`. GitHub artefaktı `mcp__github__actions_get download_workflow_run_artifact` ile alınan blob adresinden `curl` ile iniyor.

Teslim yöntemi (her yeni sürümde):
1. `main`'e push et, CI'nın bitmesini `send_later` ile bekle.
2. İş kaydında "Num plugins found: 1" ve `SUCCESS` olduğunu kontrol et.
3. `Perde-release` artefaktını indir.
4. Artefakttaki `Perde-<sürüm>-Kurulum.zip` dosyasını (içinde yalnızca Kurulum.exe) ve `installer-1-welcome.png` görüntüsünü `SendUserFile` ile gönder.

## 11. Next steps
1. **Next action:** Arayüz yenileme: önce `design:design-critique` ile şu anki arayüzü incele (`docs/qa/editor-windows-real.png`), sonra `frontend-design` ile 2–3 görsel yön taslağını Artifact sayfası olarak kullanıcıya göster; seçileni JUCE'de uygula. (Perde 1.0.2 FL Studio'da çalışıyor, ses kalitesi onaylandı.)
2. Ertelenen küçük bulguları (#7, #8, #14) düzelt; her düzeltmede önce başarısız olan bir test yaz.
3. Yeni sürümü 10. bölümdeki teslim yöntemiyle gönder; test-report'u güncelle.

## 12. Open questions ⚠️
- FL Studio denemesi nasıl geçti? (Bekleniyor: Perde listede çıktı mı, ses kalitesi, gecikme, MIDI.)
- Depo `Mucahiddddd12/perde` hâlâ herkese açık (2026-11-28 kontrolü): kapalı kod için kullanıcı Settings → General → Danger Zone → Change visibility → Private yapmalı. Yapıldı mı?
- Arayüz için beğendiği bir eklenti görünümü var mı? (sorulacak)

## 13. Re-attach checklist
- [ ] `Mucahiddddd12/perde` deposu: yeni Claude Code oturumuna kaynak olarak eklenmeli (kod, belgeler ve bu dosya orada).
- Kullanıcı 2026-11-28'de eski Perde dosyalarını (1.0.0 zip, `Perde.exe`, 1.0.1 zip) sildiğini söyledi; 1.0.2 gönderildi, FL Studio denemesi bekleniyor. Bilgisayarına uzaktan bağlanılamadı (Remote Control klasörleri bulut oturumuna kapalı; Claude masaüstü uygulamasını güncellemek yardımcı olabilir, kesin değil).
- [ ] `Frank_Ocean_-_Lost_Acapella_Studio_Quality.rar`: yalnızca kullanıcının kendi vokaliyle yeniden test gerekirse. Asla commit edilmez.

---
<sub>Audit: 13/13 sections · 18 rules · 6 corrections · 70 data points · secrets removed: none found · generated by active-memory</sub>
