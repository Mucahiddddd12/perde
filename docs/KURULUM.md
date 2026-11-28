# Perde 1.0 — Kurulum ve Kullanım (FL Studio, Windows)

Perde, vokalin perdesini seçtiğin ton ve gama göre **gerçek zamanlı** düzelten bir VST3 eklentisidir:
doğal ve fark edilmeyen düzeltmeden, robotik "hard tune" efektine kadar.

## 1. Kurulum

1. FL Studio açıksa kapat.
2. **`Perde-1.0.2-Kurulum.exe`** dosyasını çalıştır. Başlığında **"Perde 1.0.2 Kurulumu"** yazan Türkçe
   bir kurulum penceresi açılır; eklentinin kendisi açılmaz. **İleri**'ye, kurulum bitince **Bitir**'e bas.
   - Windows "Bilgisayarınız korundu" (SmartScreen) uyarısı gösterirse: **Ek bilgi → Yine de çalıştır**.
     Kurucu dijital olarak imzalı olmadığı için bu uyarı çıkar.
   - Yönetici izni isterse **Evet**.
   - Kurucu eklentiyi FL Studio'nun taradığı klasöre koyar:
     `C:\Program Files\Common Files\VST3\Perde.vst3`
3. FL Studio'yu aç: **Options → Manage plugins**. Pencerede **Find installed plugins** düğmesine bas
   (eski sürümlerde "Start scan") ve taramanın bitmesini bekle.
4. Listede **Perde** (üretici: Perde Audio) görünür. Yanındaki **yıldıza** bas. FL Studio, Mixer'daki
   eklenti menüsünde yalnızca yıldızlı (favori) eklentileri gösterir: yıldızlamazsan Perde orada çıkmaz.
5. Vokal kanalının **Mixer** insert'ine Perde'yi ekle. Reverb, delay gibi efektlerden **önce** gelsin.

Ek bir program (Visual C++ vb.) kurmana gerek yok. **Kaldırmak için:** Ayarlar → Uygulamalar →
"Perde 1.0.2 (VST3)" → Kaldır.

Kurucu kullanmak istemezsen `Perde-1.0.2-Windows-x64.zip` içindeki **`Perde.vst3` klasörünü**
`C:\Program Files\Common Files\VST3\` içine kopyala.

> **1.0.0'ı denediysen:** Eski paketteki `Perde.exe`, eklentiyi FL Studio olmadan denemek için ayrı
> çalışan bir uygulamaydı. Ona tıklamak FL Studio'ya hiçbir şey kurmaz. 1.0.1 ve sonrası bu uygulamayı artık
> içermiyor; önceki kurulumdan kalan kopyasını da siliyor.

## 2. Hızlı başlangıç

1. **Ses tipi**: Şarkıcının sesine en yakın olanı seç (Soprano, Alto, Tenor, Kalın erkek, Enstrüman).
   Doğru ses tipi perde algılamayı hem daha doğru hem daha hızlı yapar.
2. **Ton** ve **Gam**: Şarkının tonunu seç (ör. Sol + Doğal minör). Emin değilsen **Kromatik** seç:
   her yarım sese düzeltir.
3. **Hazır ayar**:
   - **Doğal**: fark edilmeyen düzeltme, vibrato korunur.
   - **Hafif Dokunuş**: çok yumuşak, %70 düzeltme.
   - **Pop Sıkı**: modern pop vokallerdeki sıkı düzeltme.
   - **Robot**: anında ve tam düzeltme (bilinen robotik efekt).

## 3. Mod: Kayıt mı, Miks mi?

| Mod | Ne zaman | Gecikme (48 kHz) |
|---|---|---|
| **Kayıt (düşük gecikme)** | Kayıt sırasında kulaklıktan dinlerken | Soprano ~10 ms · Alto ~13 ms · Tenor ~17 ms · Kalın erkek ~24 ms |
| **Miks (en iyi kalite)** | Kayıttan sonra, miks ve render | Soprano ~25 ms · Alto ~33 ms · Tenor ~45 ms · Kalın erkek ~65 ms |

FL Studio bu gecikmeyi kendisi telafi eder (Plugin Delay Compensation), yani miks sırasında vokal
müzikle kaymaz. Gecikme yalnızca canlı dinlerken hissedilir. Bu yüzden kayıtta **Kayıt** modunu,
sonra **Miks** modunu kullan. Arayüzün sağ altında o anki gecikme yazar.

**Formant koru** yalnızca Miks modunda çalışır: perde değişirken sesin rengi bozulmaz. Kayıt modunda
düzeltme her periyodu hafifçe yeniden örnekler. Tipik küçük düzeltmelerde (yarım sesten az) bu fark
edilmez, büyük kaydırmalarda ses rengi biraz değişir.

## 4. Düğmeler

- **Düzeltme hızı**: 0 ms = anında (robotik). Yükseldikçe doğal olur; 50 ms'nin üstünde vibrato korunur.
- **Nota geçişi**: Hedef nota değişince, düzeltmenin notalar arasındaki sıçramasını bu süre boyunca
  yumuşatır. Yalnızca hızlı ayarlarda (Robot, Pop Sıkı) duyulur: yavaş ayarlarda sıçrama zaten
  yumuşaktır. Şarkıcının kendi nota atlamalarını yavaşlatmaz, oktav atlamalarında hiç kayma olmaz.
- **Humanize**: Uzun tutulan notalarda düzeltmeyi yumuşatır, uzun notalar "düz çizgi" gibi duyulmaz.
- **Miktar**: Düzeltmenin yüzde kaçı uygulansın.
- **A4 referansı**: Akort referansı (normalde 440 Hz).
- **Klavye**: Turuncu tuşlar hedef notalardır. Gamdaki bir notaya tıklarsan o nota kapanır
  (kırmızı çizgi) ve ses o notaya hiç gitmez. Tekrar tıklayınca açılır.

## 5. MIDI ile kontrol (isteğe bağlı)

**MIDI** menüsü:
- **Hedef nota**: Basılı tuttuğun MIDI notasına götürür (oktavı şarkıcıya en yakın olanı seçilir).
- **Notalardan gam**: Basılı notalar o anki gamı belirler.

FL Studio'da MIDI göndermek için: Channel Rack'e boş bir **MIDI Out** kanalı ekle ve port numarasını
ayarla. Perde'nin eklenti penceresinde, sol üstteki dişli simgesinden (Wrapper settings) **MIDI input
port**'u aynı numaraya ayarla. Ardından MIDI Out kanalına piano roll'da nota yaz.

## 6. İpuçları

- Perde tek sesi (monofonik) düzeltir: koro ya da akor kayıtlarında kullanma.
- En iyi sonuç için Perde'ye kuru (efektsiz) vokal ver.
- Robot efektinde notalar arasında hafif kayma istiyorsan **Nota geçişi**ni 20–60 ms yap.
- Geniş vibratoyla Robot modunda ses komşu notalar arasında "titreyebilir". Bu sert düzeltmenin
  doğal sonucudur. İstemiyorsan Humanize'ı artır ya da Pop Sıkı ayarını kullan.

## 7. Sorun giderme

- **Eklenti listede yok**:
  1. Dosya Gezgini'nde `C:\Program Files\Common Files\VST3\` klasörünü aç. İçinde `Perde.vst3` yoksa
     `Perde-1.0.2-Kurulum.exe`'yi tekrar çalıştır.
  2. FL Studio'da **Options → Manage plugins → Find installed plugins** ile yeniden tara.
  3. Perde listede ama Mixer menüsünde yoksa: Manage plugins'te Perde'nin yanındaki yıldıza bas.
- **Ses gecikmeli geliyor (kayıtta)**: Mod'u **Kayıt** yap ve ses tipini doğru seç.
- **Bazı notalar düzelmiyor**: Ses tipi aralığının dışında kalan notalar (ör. Alto seçiliyken kalın
  erkek notaları) güvenlik için işlenmeden bırakılır. Ses tipini değiştir.
