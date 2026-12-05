# LeoRadar — Product Roadmap & Design Specification

> **Belge durumu:** Kullanıcı tarafından onaylandı — ürün yönü ve tasarım gereksinimleri
> **Hedef başlangıç sürümü:** 0.1.0
> **Teknoloji:** C++20, Qt 6 Widgets, CMake
> **Lisans:** GNU General Public License v3.0
> **Birincil platform:** Linux (öncelikle Arch Linux / CachyOS); uzun vadede Windows ve macOS

Bu belge LeoRadar'ın ürün vizyonunu, kullanıcı deneyimini, görsel dilini, işlevsel kapsamını, teknik mimarisini, kalite ölçütlerini ve geliştirme sırasını tanımlar. Burada yazanlar ürün gereksinimidir. Henüz geliştirilmemiş veya test edilmemiş özellikler tamamlanmış sayılmaz.

---

## Stabilite odaklı yürütme planı (2026-12-05)

> **Yeni birincil öncelik:** v0.1.0 sonrasında yeni özellik geliştirmeden önce mevcut ürünün doğruluğu, güvenilirliği, performansı ve yayın kalitesi güçlendirilecektir. Bu plan, aşağıdaki eski öncelik/faz listelerinden önce gelir. Eski maddeler silinmemiştir; yalnızca mevcut çalışma sırası bu bölümle belirlenir.

### S0 — 46 açık issue'nun doğrulanması ve sıralanması

- [ ] Main dalındaki güncel kodu her issue'nun dayandığı kaynak ve davranışla karşılaştır.
- [ ] Bulguları **doğrulanmış hata**, **iyileştirme/teknik borç**, **tekrar/çakışma** veya **kanıt bekleyen bulgu** olarak sınıflandır.
- [ ] Her bulgu için tekrar üretme senaryosu, etkilenen platformlar, kabul kriteri ve gerekli regresyon testini belirle.
- [ ] Öncelik ve bağımlılıkları belirle; yalnızca kaynak incelemesine dayanan bulguları doğrulanmış hata olarak işaretleme.
- [ ] Issue listesini uygulama sırasına dönüştür; bu aşamada issue kapatma veya kapsamı daraltma yalnızca gerçek çözüm ve doğrulama sonrasında yapılmalı.

### S1 — Ağ kapsamı ve cihaz kimliği doğruluğu

**İlk uygulama önceliği: yanlış arayüzde tarama ve yanlış cihaz kimliği üretme risklerini kapatmak.**

- [ ] ICMP ve diğer keşif sağlayıcılarının seçilen ağ arayüzü/kaynak adresiyle doğru bağlandığını doğrula; desteklenmeyen veya kullanılamayan arayüzde sessizce başka rotaya düşme.
- [ ] Özel CIDR taramasında gerçek çıkış rotasını ve arayüz değişikliklerini izle; canlı izlemeyi kapsam değiştiğinde güvenli biçimde durdur veya yeniden onay iste.
- [ ] MAC kanıtlarını kaynak, zaman ve güven düzeyiyle ele al; çelişen MAC gözlemlerinde mevcut cihaz kimliğini sessizce ezme.
- [ ] DHCP/IP değişimini, IP'nin başka cihaza atanmasını ve aynı MAC'in birden fazla IP'de görünmesini birbirinden ayır.
- [ ] Birden fazla adaptör, çakışan alt ağlar, VPN/rota değişimi ve arayüz kaybı için kontrollü entegrasyon/regresyon testleri ekle.

**İlgili ilk inceleme kümesi:** #4, #5, #16 ve cihaz kimliği/IP hareketiyle ilgili bulgular.

### S2 — Canlı izleme ve envanter tutarlılığı

- [ ] Her tarama turunun güncel kanıtını, önceki turlardan kalan kimlik metadata'sını ve komşu önbelleği verisini birbirinden ayır.
- [ ] Eski neighbor-cache girdilerinin cihazın son görülme zamanını yenilemesini veya cihazı güncelmiş gibi göstermesini engelle.
- [ ] ICMP/ARP/servis keşfi sonuçlarının farklı zamanlarda gelmesi durumunda hostname, MAC ve vendor bilgisini kaybetmeden birleştir; eski erişilebilirlik durumunu yeni kanıt gibi kullanma.
- [ ] Tamamlanmamış, iptal edilmiş veya hata veren turdan cihazın kaybolduğu sonucunu çıkarma.
- [ ] Cihaz IP değişimi, IP yeniden kullanımı, gecikmiş DNS zenginleştirmesi, eksik komşu tablosu ve ardışık canlı tarama senaryolarını test et.
- [ ] Ağ/arayıüz değişiminde router, Wi-Fi ölçümü, topoloji ve güvenlik baseline verilerinin önceki kapsama ait kalmasını önle.

**İlgili ilk inceleme kümesi:** #6–#10, #25 ve canlı veri eskiliğiyle ilgili bulgular.

### S3 — Geçmiş ve kalıcı veri güvenilirliği

- [ ] Eşzamanlı geçmiş yazma/okuma işlemlerinde kayıt kaybı, bozulma ve yarış durumlarını doğrula.
- [ ] Atomik kayıt, hata sonrası kurtarma, bozuk dosya davranışı ve salt okunur/izin sorunlarını test et.
- [ ] Şema sürümü ve migration yaklaşımını netleştir; eski geçmiş dosyaları için geriye dönük uyumluluk testleri ekle.
- [ ] Eksik/iptal edilmiş taramaların geçmiş karşılaştırmalarında yanlış pozitif/negatif değişiklik üretmesini önle.
- [ ] Geçmiş ve dışa aktarma işlemlerinin büyük envanterlerde bellek ve UI yanıt verebilirliğine etkisini ölç.

**İlgili ilk inceleme kümesi:** #19 ve geçmiş/karşılaştırma doğruluğuna ilişkin issue'lar.

### S4 — Büyük ağlarda performans ve arayüz doğruluğu

- [ ] Temsili küçük, orta ve büyük ağ envanterleriyle başlangıç, tarama, filtreleme, sıralama, seçim ve dışa aktarma performansını ölç.
- [ ] Ağ haritasında her cihaz güncellemesinde tüm sahneyi yeniden kurma maliyetini ölç; gerekirse artımlı güncelleme ve görünür alan odaklı çizim uygula.
- [ ] Cihaz tablosu filtrelerinin ve sıralamasının metinsel gösterime değil doğru veri tiplerine dayanmasını sağla.
- [ ] Eski veriyi güncel veri gibi göstermeyen zaman/kanıt göstergelerini tüm ilgili ekranlarda tutarlı hale getir.
- [ ] Optimizasyonları profil ve regresyon testleriyle doğrula; ölçüm olmadan büyük mimari yeniden yazım yapma.

**İlgili ilk inceleme kümesi:** #20 ve #45–#48.

### S5 — CI, yayın ve platform kabul kapıları

- [ ] Yayın öncesi sürüm, kaynak commit, platform matrisi, test ve artifact doğrulamalarını tek bir izlenebilir akışta birleştir.
- [ ] Başarısız/yarıda kalan release işlerinden güvenli toparlanma ve tekrar çalıştırma senaryolarını doğrula.
- [ ] Release checklist durumunu gerçek CI ve yayın sonuçlarıyla senkronize et.
- [ ] Desteklenen platformlarda temiz kurulum, açılış, temel tarama, iptal, kaldırma ve yükseltme testleri ekle.
- [ ] macOS imzalama/notarization, artifact bütünlüğü, SBOM ve yayın güvenliği gereksinimlerini platform kapsamına göre tamamla.

**İlgili ilk inceleme kümesi:** #34–#35 ve yayın/dağıtım kalite kapıları.

### S6 — Stabilite kapısından sonra ürün geliştirme

- [ ] S1–S5 kapsamındaki kritik ve yüksek öncelikli doğrulanmış sorunlar çözülmeden yeni büyük özellik fazına geçme.
- [ ] IPv6, daha kapsamlı TCP/UDP taraması ve ileri servis analizi gibi ürün geliştirmelerini stabilite sonuçlarına göre yeniden sırala.
- [ ] Yeni özellikler için açık kullanıcı kapsamı, kaynak sınırları, platform davranışı, gizlilik ve regresyon testleri tanımla.

### Stabilite tamamlanma ölçütü

- Kritik/yüksek öncelikli doğrulanmış issue'lar çözülmüş veya gerekçeli biçimde ertelenmiş olmalı.
- Ağ kapsamı, arayüz seçimi, cihaz kimliği ve canlı izleme için regresyon/entegrasyon testleri bulunmalı.
- Geçmiş kayıtları ve ağ haritası için eşzamanlılık, veri tutarlılığı ve performans testleri geçmeli.
- İlgili platform CI işleri ve release doğrulamaları başarılı olmalı.
- README, mimari belgeler, release checklist ve roadmap gerçek uygulama durumuyla tutarlı olmalı.

**Yürütme kuralı:** Önce S0 doğrulama ve issue sıralaması yapılır; ardından S1'den başlayarak sırayla ilerlenir. Her issue kod, test ve ilgili platform doğrulamasıyla çözülür. Bu plan boyunca mevcut kullanıcıya dönük özellikler korunur; kapsam dışı refactor veya yeni özellik eklenmez.

---

## Önceki teknik öncelikler ve ürün fazları (referans)

## Uygulama öncelikleri ve yürütme sırası (2026-12-03) — tarihsel sıra

Bu bölüm, önceki kod incelemesinde belirlenen tüm kalite ve ürün geliştirme ihtiyaçlarını tek bir bağlayıcı sıraya koyar. Aşağıdaki sıra, eski faz başlıklarından önce gelir; fazlardaki maddeler bu önceliklerle birlikte değerlendirilir. Mevcut davranış ve özellikler korunur. Bir iş ancak kod, uygun testler ve ilgili CI/platform doğrulaması tamamlandığında bitmiş sayılır.

### P0 — Doğruluk ve güvenilirlik açıklarını kapat

1. **Windows ICMP hata ayrımını düzelt:** Windows'ta ping sürecinin her sıfır dışı çıkış kodunu `NoResponse` sayma yaklaşımını kaldır. Tercih edilen çözüm yerel Windows ICMP API adaptörüdür; erişim/izin, API ve sistem hataları gerçek hata olarak raporlanmalı, yalnızca hedef yanıt vermediğinde `NoResponse` dönmelidir. Linux/macOS davranışı korunmalı.
2. **Özel CIDR için gerçek çıkış arayüzünü belirle:** Kullanıcının seçtiği adaptör ile özel hedef CIDR'ın işletim sistemi yönlendirme tablosuna göre kullandığı arayüz farklıysa, komşu tablosu sorgusunu yanlış arayüzde yapma. Hedef rotası/çıkış arayüzü güvenilir biçimde çözümlenmeli; çözümlenemiyorsa MAC zenginleştirmesi açıkça atlanmalı ve yanıltıcı veri gösterilmemeli.
3. **İptal semantiğini tamamla:** Probe `Cancelled` döndürdüğü halde ScanController iptal token'ı etkin değilse rapor, ilerleme ve tamamlanma durumlarının tutarlı kaldığını belirle. Probe kaynaklı iptal, genel hata veya sessiz başarı olarak yanlış sınıflandırılmamalı.
4. **Minimum Qt sürümünü CI'da doğrula:** Projenin ilan edilen minimumu Qt 6.4'tür. Güncel Qt 6.8.x platform matrisini korurken ayrı bir Qt 6.4 derleme + CTest işi ekle. Uygun platformda minimum sürümde gerçek API uyumluluğunu doğrula.
5. **Gerçekçi entegrasyon ve yaşam döngüsü testleri ekle:** Kontrollü yerel hedef/fake ağ adaptörleriyle ICMP ve komşu tablosu entegrasyonu; tekrarlanan tarama, pencere kapanırken tarama, eşzamanlı sonuç callback'leri, yinelenen cihaz gözlemlerinin birleştirilmesi ve probe kaynaklı iptal senaryolarını kapsa. Platforma özgü davranışları CI'da mümkün olan yerde, diğerlerini belgelenmiş manuel testlerle doğrula.
6. **Bellek/iş parçacığı güvenliği kapısı ekle:** Uygun Linux CI işinde AddressSanitizer ve UndefinedBehaviorSanitizer yapılandırmasını çalıştır; mevcut normal build/test matrisini koru. Sanitizer uyumsuzlukları gerekçelendirilmeden kalite kapısı atlanmamalı.

### P1 — Sürdürülebilir mimari ve bakım kalitesi

1. **ScanWorkflow uygulama sınırı:** MainWindow'da kalan tarama isteği oluşturma, adaptör bağlamı, tarama başlat/durdur koordinasyonu, generation ve DNS/inventory olay yönlendirmesini ölçülü biçimde application katmanına taşı. Quick Scan tek tık davranışını ve mevcut UI sinyallerini koru; yeni workflow için deterministik testler ekle.
2. **DevicesPage okunabilirliği:** Yoğun/tek satıra sıkıştırılmış menü, tablo, filtre ve CSV kodunu davranışı değiştirmeden küçük özel metotlara/bileşenlere ayır. Sadece gerçek ölçek veya tip güvenliği ihtiyacı kanıtlanırsa QStandardItemModel yerine typed QAbstractTableModel ve IP indekslemesine geç; sırf mimari görünüm için yeniden yazma yapma.
3. **Model ve filtre doğruluğu:** DisplayRole metinlerine bağlı filtrelemeyi gerektiğinde typed role/alanlarla güçlendir; IP, durum, MAC ve hostname filtrelerinin tutarlı ve test edilebilir olmasını sağla. Mevcut sütunlar, sıralama, filtreler, kopyalama ve CSV dışa aktarma korunmalı.
4. **Dokümantasyon senkronizasyonu:** README proje ağacını gerçek kaynak yapısıyla güncelle; mimari belgelerde tema seçenekleri, uygulama katmanları, keşif yöntemleri ve veri akışını gerçek kodla eşleştir; roadmap'teki tamamlanmış Reverse DNS ve CSV işaretlerini, UI/APP checklist'lerini doğrulanmış duruma göre düzelt. README'deki eski özellik ve sürüm durumu ifadelerini de güncelle.

### P2 — Kullanıcıya dönük keşif özellikleri

1. **Tarama profilleri:** Quick Scan mevcut varsayılan olarak kalacak şekilde formal Quick/Full/Port/Custom profil modeli, kapsam açıklaması ve güvenli varsayılanlar ekle.
2. **Aktif ARP keşfini tamamla:** Linux uygulamasını gerçek yerel ağ entegrasyon testleriyle doğrula; Windows/macOS için uygun platform adaptörlerini ekle veya desteklenmeyen durumları açıkça göster. Komşu tablosu okuması ile aktif ARP'yi ayrı tut; sessiz cihazı Offline sayma.
3. **TCP Connect taraması:** Kullanıcının açıkça seçtiği hedef ve port aralığında, sınırlı concurrency/timeout ile güvenli TCP connect taraması ekle; port sonuçlarını cihaz ayrıntılarına bağla.
4. **MAC vendor lookup:** Sürümlenebilir OUI veri kaynağı, güncelleme/lisans açıklaması ve tahmin niteliğini belirten vendor sunumu ekle.
5. **Kalıcı geçmiş ve ek dışa aktarma:** Mevcut CSV dışa aktarmayı koru; şema sürümü/migration testleriyle yerel tarama geçmişi, JSON ve TXT raporu, yeniden açma ve karşılaştırma ekle.
6. **Network Map:** Yalnızca gerçek keşif verisinden türetilen, fiziksel bağlantı iddiasında bulunmayan ölçeklenebilir harita oluştur; Devices seçimiyle senkronize et.
7. **UDP ve servis tespiti:** TCP kapsamı ve güvenlik kontrolleri olgunlaştıktan sonra açık kullanıcı kapsamı, timeout ve sınırlı kaynak kullanımıyla ekle.

### P3 — Ürünleştirme ve son kalite kapıları

- README/kullanıcı dokümantasyonu, erişilebilirlik, klavye navigasyonu, yüksek DPI ve dar pencere kontrolleri.
- Arch/CachyOS kurulum-kaldırma testi; Debian/Ubuntu, AppImage, Fedora, Windows ve macOS paketleme öncelikleri.
- Temiz ortam kabul testleri, performans profili, gizlilik/güvenlik incelemesi ve 1.0.0 hazırlığı.

**Çalışma kuralı:** Her adımda önce main dalının güncel hali incelenir; değişiklik küçük ve odaklı tutulur; mevcut özelliklerin regresyon testleri eklenir; build/CTest ve ilgili CI sonuçları görülmeden tamamlandı işaretlenmez. Kullanıcı açıkça analiz/değişiklik yapma sınırı koymadıkça onaylanan sıradaki işe geçilir.

---

## Alpha release hazırlığı (güncel uygulama durumu)

Bu ürün gereksinimleri tarihsel hedefleri de içerir. Güncel yayın koşulları [docs/release-checklist.md](docs/release-checklist.md) belgesinde takip edilir. Özellikle MAC/OUI, aktif ARP, yerel servis keşfi, geçmiş, haritalar ve dağıtım altyapısındaki kod değişiklikleri, CI ve gerçek cihaz doğrulamaları ayrı ele alınır.

## 1. Ürün vizyonu

**LeoRadar**, kullanıcının sahip olduğu veya tarama izni bulunan ağları keşfetmek, ağdaki cihazları anlaşılır biçimde tanımlamak ve uygulanabilir teknik bilgi sunmak için geliştirilen modern, açık kaynaklı, modüler bir masaüstü ağ keşif ve analiz uygulamasıdır.

LeoRadar; Angry IP Scanner'ın tarama esnekliğini, Fing'in kullanıcı dostu sunumunu ve Zenmap'in gelişmiş analiz/tekrarlanabilir tarama yaklaşımını bir araya getirmeyi hedefler. Bu uygulamaların markaları veya arayüzleri kopyalanmayacak; iyi tasarım ve iş akışı fikirleri LeoRadar'ın kendi kimliğiyle uygulanacaktır.

### Temel ürün ilkeleri

1. **Kolay başlangıç:** Kullanıcı uygulamayı açtıktan sonra ağını seçip birkaç adımda tarama başlatabilmeli.
2. **Güçlü keşif:** Tek bir yönteme, özellikle yalnızca ICMP ping'e bağımlı olunmamalı.
3. **Canlı geri bildirim:** Bulunan cihazlar tarama sürerken görünmeli ve yeni bilgiler geldikçe güncellenmeli.
4. **Anlaşılır sonuçlar:** Teknik ayrıntılar gerektiğinde sunulmalı; varsayılan görünüm karmaşık olmamalı.
5. **Kullanıcı kontrolü:** Tarama durdurulabilmeli; kapsam, yöntemler ve olası etkiler açıkça gösterilmeli.
6. **Modüler mimari:** Yeni keşif yöntemleri ana uygulamayı yeniden yazmadan eklenebilmeli.
7. **Güvenilirlik:** Hatalar, zaman aşımları, iptal ve ağ arayüzü değişiklikleri kontrollü yönetilmeli.
8. **Açık kaynak ve taşınabilirlik:** Kod test edilebilir, belgelenmiş ve mümkün olduğunca platformlar arası olmalı.

### Hedef kullanıcılar

- Ev veya küçük ofis ağındaki cihazları görmek isteyen kullanıcılar.
- Linux kullanıcıları ve sistem yöneticileri.
- Ağ sorunlarını teşhis eden teknik kullanıcılar.
- İleri aşamalarda port ve servis bilgilerini incelemek isteyen kullanıcılar.

### Kapsam ve etik sınır

İlk ürün odağı yerel ağ keşfidir. Port taraması ve daha ileri analizler açık kullanıcı seçimi gerektirmelidir. Uygulama hedef kapsamını ve tarama etkisini kullanıcıdan saklamamalıdır.

---

## 2. Ürün referansları

| Referans | Öğrenilecek yaklaşım | LeoRadar karşılığı |
|---|---|---|
| Angry IP Scanner | Hedef belirleme esnekliği, paralel keşif, modüler bilgi toplayıcılar, dışa aktarma | CIDR/IP aralığı, keşif modülleri, sonuç tablosu |
| Fing | Ağ görünümünü anlaşılır sunma, cihaz türleri/durumları, sade başlangıç | Dashboard, cihaz sınıflandırma, yeni/bilinmeyen cihaz vurgusu |
| Zenmap / Nmap | Tarama profilleri, ayrıntılı host görünümü, tekrarlanabilir taramalar, geçmiş | Quick/Full/Port/Custom profilleri, cihaz ayrıntıları ve geçmiş |
| Advanced IP Scanner | Basit tarama akışı, tablo üzerinden hızlı inceleme | Hızlı başlangıç, kolay seçilebilir cihaz satırları |

Bunlar tasarım ve iş akışı referanslarıdır; LeoRadar'ın kendine ait marka kimliği ve kullanıcı akışı olacaktır.

---

## 3. Görsel kimlik ve tasarım sistemi

### 3.1 Genel görünüm

- Modern, profesyonel, koyu temalı masaüstü uygulaması.
- Ana renk yaklaşımı: koyu lacivert/siyaha yakın yüzeyler ve elektrik mavisi/cyan vurgu rengi.
- Ağ ve radar çağrışımı yapan sade ikonografi.
- Temiz tipografi, dengeli boşluklar ve kolay taranabilir bilgi hiyerarşisi.
- Gereksiz dekorasyon, aşırı gradient, yoğun neon ve kalabalık paneller kullanılmamalı.
- Tasarım Qt6 Widgets ile yerel masaüstü davranışlarına uygun uygulanmalı.
- Farklı pencere boyutları ve ekran ölçeklendirmelerinde kullanılabilir olmalı.

### 3.2 Renk paleti

Aşağıdaki değerler başlangıç tasarım token'larıdır; kontrast ve gerçek ekran testleriyle iyileştirilebilir.

| Token | Önerilen değer | Kullanım |
|---|---|---|
| Background | #101722 | Ana pencere zemini |
| Surface | #192635 | Kartlar ve paneller |
| Surface elevated | #202F40 | Açılır alanlar, seçili satırlar |
| Border | #293849 | Ayırıcılar ve kenarlıklar |
| Primary | #2796DC | Ana aksiyonlar ve seçili öğeler |
| Accent | #53B9FF | Radar/aktif vurgu |
| Text primary | #E6EDF5 | Ana metin |
| Text secondary | #A7B8C9 | İkincil bilgi |
| Success | #65D9A0 | Online / başarılı |
| Warning | #F2C66D | Uyarı / kısmi bilgi |
| Error | #F07878 | Hata / başarısız |

Durum renkleri yalnızca renkle anlatılmamalı; metin veya ikonla da belirtilmelidir. Kontrast için WCAG AA hedefleri gözetilmelidir.

### 3.3 Bileşen kuralları

- Tutarlı köşe yuvarlaklığı ve boşluk ölçeği kullanılmalı.
- Birincil eylem belirgin, ikincil eylemler daha sakin görünmeli.
- Tablo satırlarında hover ve seçili durumları net olmalı.
- Durum rozetleri kısa ve metinli olmalı: Online, Offline, Unknown, Scanning.
- İkonlar aynı çizgi/ağırlık ailesinden seçilmeli.
- Tooltip'ler teknik terimleri kısa biçimde açıklamalı.
- Uzun IP, hostname ve MAC değerleri pencereyi bozmamalı; gerektiğinde kopyalanabilmeli.
- Boş, yükleniyor, hata, kısmi sonuç ve sonuç bulunamadı durumları tasarlanmalı.

---

## 4. Uygulama bilgi mimarisi ve ana pencere

Ana pencere beş ana alana dayanmalıdır:

1. **Üst başlık alanı:** LeoRadar kimliği, mevcut ağ/arayüz bağlamı ve uygulama durumu.
2. **Sol gezinme:** Overview, Devices, Network Map, Scanner, History, Settings.
3. **Ana içerik:** Seçilen bölümün içeriği.
4. **Bağlamsal ayrıntı paneli:** Seçilen cihaz veya tarama hakkında ayrıntılar.
5. **Alt durum alanı:** Tarama durumu, ilerleme, bulunan cihaz sayısı, hata/uyarı özeti.

### 4.1 Overview

Ağ durumunu ilk bakışta anlaşılır sunar.

Özet kartları:
- Discovered devices
- Online devices
- Unknown devices (uygulanabilir olduğunda)
- Open ports (port taraması yapılmışsa)

İçerik:
- Aktif ağ arayüzü ve CIDR.
- Son taramanın zamanı ve durumu.
- Hızlı tarama başlatma.
- Son keşfedilen cihazlar.
- Son taramadan beri görülen değişiklikler (değişiklik takibi geliştirildiğinde).

Özet değerleri gerçek tarama verisinden gelmeli; sabit veya örnek sayılar üretim arayüzünde gösterilmemelidir.

### 4.2 Devices

Cihaz envanterinin ana görünümüdür.

Önerilen sütunlar:
- Status
- IP Address
- Hostname
- MAC Address
- Vendor
- Latency
- Open Ports
- Services

Kurallar:
- Sütunlar sıralanabilir ve filtrelenebilir olmalı.
- Sütun görünürlüğü ve sıralama tercihi ayarlanabilmeli.
- Arama IP, hostname, MAC ve vendor üzerinde çalışmalı.
- Online/Offline/Unknown filtreleri olmalı.
- Cihaz satırına tıklanınca ayrıntı paneli açılmalı.
- Sonuçlar geldikçe tablo güncellenmeli.
- Eksik bilgi yanlış veya kesin bilgi gibi sunulmamalı.

### 4.3 Device details

Seçilen cihaz için sekmeli veya bölümlü ayrıntı paneli:

- **Overview:** IP, hostname, MAC, vendor, durum, ilk/son görülme.
- **Connectivity:** Kullanılan keşif yöntemleri, ping yanıtı, gecikme ve zaman bilgileri.
- **Ports:** Port numarası, TCP/UDP, durum ve servis (port taraması varsa).
- **Services:** Tespit edilen servis/protokol ve tespit yöntemi.
- **History:** Cihazın önceki taramalardaki görünümü (geçmiş desteği geldiğinde).

Tahmini vendor veya servis bilgisi kesin gerçek gibi gösterilmemeli.

### 4.4 Network Map

Ağdaki cihazları görsel olarak inceleme alanı.

- İlk sürümde basit ve performanslı bir topoloji görünümü yeterlidir.
- Gateway ve taranan cihazlar görsel olarak ayrılmalı.
- Cihaz seçimi Devices görünümüyle senkronize olmalı.
- Çok sayıda cihazda harita okunabilir kalmalı.
- Harita, gerçek fiziksel bağlantıyı bildiğini iddia etmemeli; yalnızca keşfedilen ilişkileri göstermeli.
- Temel keşif ve veri modeli güvenilir hale geldikten sonra geliştirilmelidir.

### 4.5 Scanner

Yeni tarama oluşturma ve çalıştırma alanı.

Gerekli kontroller:
- Network interface seçimi (Wi-Fi, Ethernet ve kullanılabilir diğer IPv4 arayüzleri).
- Seçili arayüzün yerel IPv4 ağını otomatik algılama.
- İlk kullanımda tek tıklamayla Quick Scan; CIDR/IP aralığı elle girme yalnızca daha sonra eklenecek gelişmiş hedef ayarlarında.
- Tarama profili seçimi.
- Gelişmiş ayarlar.
- Start Scan / Stop Scan.
- Tarama ilerlemesi, bulunan cihaz sayısı ve aktif durum.

### 4.6 History

- Önceki taramaları listeleme.
- Başlangıç/bitiş zamanı, hedef ağ, profil ve sonuç sayısı.
- Bir tarama sonucunu yeniden açma.
- İki taramayı karşılaştırma (sonraki aşama).
- Geçmiş verisini temizleme ve saklama politikasını ayarlama.

### 4.7 Settings

- Tema (ilk sürüm koyu tema; açık tema daha sonra değerlendirilebilir).
- Varsayılan arayüz ve tarama profili.
- Timeout ve eşzamanlılık sınırları.
- Varsayılan dışa aktarma konumu/biçimi.
- Geçmiş saklama ayarları.
- Gelişmiş tarama izinleri ve uyarılar.
- Uygulama hakkında, sürüm ve lisans bilgisi.

---

## 5. Tarama oluşturma ve kullanıcı akışı

### 5.1 İlk kullanım

1. Kullanıcı uygulamanın amacını kısa bir karşılama ekranında görür.
2. Aktif, loopback olmayan IPv4 arayüzleri (Wi-Fi/Ethernet) otomatik listelenir.
3. Kullanıcı kullanılacak ağ adaptörünü seçer; yerel CIDR arka planda otomatik hesaplanır ve normal kullanımda gösterilmesi/girilmesi gerekmez.
4. Kullanıcı tek bir Quick Scan düğmesiyle seçili arayüzün yerel ağını tarar.
5. Manuel CIDR/IP aralığı yalnızca ileride eklenecek gelişmiş tarama hedefi ayarlarında sunulur.

Otomatik algılama başarısız olursa uygulama bunu açıkça söylemeli ve manuel giriş sunmalıdır. Sessizce yanlış arayüz veya hedef seçilmemelidir.

### 5.2 Tarama profilleri

| Profil | Amaç | Hedef davranış |
|---|---|---|
| Quick Scan | Hızlı cihaz keşfi | Yerel ağda düşük etkili temel keşif |
| Full Scan | Daha fazla cihaz bilgisi | Etkin keşif modülleriyle ek bilgi toplama |
| Port Scan | Port analizi | Kullanıcının seçtiği port kapsamını tarama |
| Custom | Deneyimli kullanıcı | Yöntem, timeout, eşzamanlılık ve port seçenekleri |

Profil isimleri ne yapıldığını anlatmalıdır. Port Scan ve Custom kapsamı açıkça gösterilmeli; kullanıcı onayı olmadan genişletilmemelidir.

### 5.3 Tarama sırasında

- Tarama gerçek zamanlı ilerlemeli.
- Her yeni cihaz UI modeline güvenli biçimde aktarılmalı.
- Aynı cihazın yeni bilgileri geldikçe tek kayıt güncellenmeli; yinelenen satırlar oluşmamalı.
- İlerleme yüzdesi yalnızca gerçek iş miktarı biliniyorsa gösterilmeli; bilinmiyorsa belirsiz ilerleme animasyonu kullanılmalı.
- Bulunan cihaz sayısı ve tamamlanan/başarısız işler gösterilmeli.
- Stop işlemi tüm iş parçacıklarına ve alt süreçlere iptal iletmeli.
- Kullanıcı tarama sürerken sonuçları inceleyebilmeli.
- Aktif tarama sırasında dışa aktarma tutarlı bir sonuç anlık görüntüsü kullanmalı.

### 5.4 Tarama bitince

- Tamamlandı / kısmen tamamlandı / iptal edildi / hata durumlarından doğru olanı göster.
- Özet ve uyarıları sun.
- Sonuçları filtreleme, sıralama ve dışa aktarma olanağı ver.
- Aynı profille yeniden taramayı kolaylaştır.

---

## 6. Keşif motoru ve işlevsel kapsam

Keşif motoru bağımsız modüllerden oluşmalı ve modüller ortak bir sonuç modeline veri sağlamalıdır.

| Modül | Amaç | Öncelik |
|---|---|---|
| Interface Discovery | Aktif arayüz, IPv4, netmask/prefix ve route bilgisi | P0 |
| CIDR Parser | IPv4 CIDR ve sınır doğrulaması | P0 |
| ICMP Discovery | Ping yanıtı ve gecikme | P0 |
| ARP Discovery | Aynı Layer-2 ağdaki cihazlar ve MAC | P0 |
| Reverse DNS | IP adresinden hostname | P1 |
| MAC Vendor Lookup | OUI verisinden üretici tahmini | P1 |
| TCP Connect Scan | Seçili portlarda TCP bağlantı testi | P1 |
| UDP Discovery | Seçili UDP servislerini kontrollü sorgulama | P2 |
| Service Detection | Port/servis protokolü hakkında ek bilgi | P2 |
| Change Detection | Önceki taramayla yeni/kaybolan/değişen cihazları karşılaştırma | P2 |

### Teknik ve doğruluk ilkeleri

- ICMP yanıt vermeyen cihaz otomatik olarak kesin Offline sayılmamalı; diğer yöntemlerin sonuçlarına göre Unknown/Unreachable ayrımı yapılmalı.
- ARP yalnızca aynı yerel Layer-2 segmentinde kullanılabilir; uzak ağlarda ARP sonucu beklenmemeli.
- ARP için gerekli işletim sistemi izinleri ve platform farklılıkları açıklanmalı.
- Ping komutu bağımlılığı (ör. Linux'ta iputils) belgelenmeli; mümkün olduğunda platforma uygun soyutlama kullanılmalı.
- Reverse DNS yavaş veya başarısız olabilir; ana tarama akışını bloke etmemeli.
- Vendor bilgisi MAC OUI verisine dayanmalı ve veri tabanı güncelleme yöntemi belgelenmeli.
- TCP/UDP taraması yalnızca seçilen hedef ve port kapsamı içinde çalışmalı.
- Ağ hataları ve zaman aşımları uygulamayı çökertmemeli.

---

## 7. Teknik mimari

### 7.1 Teknoloji tercihleri

- C++20
- Qt 6 Widgets
- Qt Network
- Qt Concurrent (gerektiği yerde ve sınırlandırılmış eşzamanlılıkla)
- CMake
- CTest
- Geliştirme derlemesinde Ninja önerilir.

İlk aşamada Rust/C++ köprüsü yerine C++20 + Qt6 seçilmiştir. Qt'nin yerel API'leri, masaüstü entegrasyonu ve bakım kolaylığı temel gerekçelerdir.

### 7.2 Katmanlar

1. **Presentation/UI:** Pencereler, sayfalar, diyaloglar, stil ve kullanıcı etkileşimi.
2. **Application Controller:** Tarama yaşam döngüsü, profiller, iptal, ilerleme ve uygulama akışı.
3. **Domain/Data Model:** Device, ScanRequest, ScanResult, ScanProfile ve geçmiş modelleri.
4. **Discovery Modules:** ARP, ICMP, DNS, TCP, UDP ve servis tespiti.
5. **Platform Layer:** Linux/Windows/macOS'a özgü ağ ve süreç işlemleri.
6. **Persistence & Export:** Ayarlar, tarama geçmişi, CSV/JSON/TXT dışa aktarma.

### 7.3 Hedef kaynak düzeni

Aşağıdaki düzen nihai hedef değil, büyüyen özellikleri birbirinden ayıran **kademeli mimari hedefidir**. Mevcut dosyalar yalnızca gerçek bir sorumluluk sınırı oluştuğunda taşınır; toplu yeniden adlandırma veya boş klasör/dosya üretimi yapılmaz.

    LeoRadar/
    ├── .github/workflows/
    ├── docs/
    │   ├── architecture.md
    │   ├── design-system.md
    │   ├── testing.md
    │   └── decisions/                 # Mimari karar kayıtları (gerektikçe)
    ├── resources/
    │   ├── icons/
    │   └── styles/
    │       ├── dark-gold/
    │       └── ...                     # Yalnızca gerçekten desteklenen temalar
    ├── src/
    │   ├── app/                        # QApplication kurulumu ve composition root
    │   ├── ui/
    │   │   ├── shell/                  # MainWindow, navigation, top/status bars
    │   │   ├── pages/                  # Overview, Devices, Scanner, History, Settings
    │   │   ├── widgets/                # Tekrar kullanılabilir sunum bileşenleri
    │   │   ├── dialogs/
    │   │   └── theme/                  # ThemeManager, loader, UI tokenları
    │   ├── application/
    │   │   ├── services/               # Use-case servisleri
    │   │   ├── scanning/               # ScanController, lifecycle, cancellation
    │   │   └── profiles/               # Quick/Full/Port/Custom profilleri
    │   ├── core/
    │   │   ├── models/                 # Device, ScanRequest, ScanResult
    │   │   ├── interfaces/             # Discovery/persistence portları
    │   │   └── policies/               # Doğruluk ve kapsam kuralları
    │   ├── discovery/                  # Protokol keşif adaptörleri
    │   ├── platform/                   # OS-specific ağ/process/izin adaptörleri
    │   ├── storage/                    # Yerel depo, şema ve migration
    │   └── export/                     # CSV/JSON/TXT adaptörleri
    ├── tests/
    │   ├── unit/
    │   ├── integration/
    │   ├── ui/
    │   └── fixtures/
    ├── packaging/ (arch, deb, rpm, windows, macos)
    ├── CMakeLists.txt
    ├── README.md
    ├── LICENSE
    └── roadmap.md

#### Mimari sınırlar

- **UI → Application → Core** yönünde bağımlılık kurulur. UI doğrudan tarama adaptörlerini veya platform API'lerini çağırmaz.
- Core; Qt Widgets, işletim sistemi API'leri ve GUI tiplerinden bağımsız kalır. Qt bağımlılıkları yalnızca gerçek ihtiyaç varsa sınır katmanlarında tutulur.
- Application tarama use-case'lerini koordine eder; keşif yöntemlerinin ayrıntılarını interface/port arkasında tutar.
- Discovery protokol davranışını, Platform işletim sistemine özgü uygulamayı üstlenir. Linux raw socket kodu UI veya domain katmanına sızmaz.
- Storage şema sürümü ve migration kullanır; UI modelleri veritabanı şemasına bağlanmaz.
- Export ortak ScanResult/Device verisini dosya biçimine dönüştürür; tarama motoruna bağımlı olmaz.
- UI/theme tema seçimi, kaynak yükleme, fallback ve kullanıcı tercihini tek noktadan yönetir.
- Klasörler ancak gerçek kod taşınacağı/oluşturulacağı aşamada açılır. Küçük modüller sırf şemaya uysun diye parçalanmaz.
- CMake hedefleri de sorumluluk sınırlarını yansıtır; katmanlar bağımsız test edilebilir olmalıdır.

#### Geçiş sırası

1. Tema yükleme ve ayar saklama sorumluluğunu ui/theme altında toplamak.
2. MainWindow'u shell ve gerçek sayfa bileşenlerine ayırmak; mevcut davranışı regresyon testleriyle korumak.
3. Tarama yaşam döngüsünü UI'dan application/scanning katmanına taşımak.
4. Device/scan modellerini ve discovery portlarını netleştirerek bağımlılık yönünü tersine çevirmek.
5. Discovery adaptörlerini protokol ve platform sorumluluklarına göre ayırmak.
6. History, storage ve export özelliklerini migration ve entegrasyon testleriyle eklemek.

Her adım küçük, derlenebilir ve geri alınabilir commitlerle uygulanır.
---

## 8. Dışa aktarma, geçmiş ve veri yönetimi

Hedef formatlar:
- **CSV:** Elektronik tablo ve kolay inceleme.
- **JSON:** Otomasyon ve diğer araçlarla entegrasyon.
- **TXT:** Hızlı, okunabilir özet.

Dışa aktarma:
- Aktif tarama sırasında tutarlı sonuç anlık görüntüsü kullanmalı.
- UTF-8 ve doğru CSV escaping uygulamalı.
- Tarih/saat, hedef ağ, profil ve keşif yöntemleri gibi metadata içermeli.
- Eksik alanları boş bırakmalı; uydurma değer üretmemeli.

Geçmiş:
- İlk aşamada yerel depolama.
- Saklama ve temizleme kullanıcı kontrolünde.
- Kullanıcı onayı olmadan ağ envanteri veya tarama geçmişi dış servise gönderilmemeli.

---

## 9. Güvenlik, gizlilik ve izinler

- Varsayılan hedef yerel ağdır.
- Kullanıcı tarama hedefini ve kapsamını her zaman görebilmelidir.
- Geniş ağ veya port taraması için açık kapsam ve uyarı sunulmalıdır.
- Gereken ayrıcalıklar mümkün olan en dar kapsamda istenmelidir.
- Uygulama normal cihaz keşfi için mümkün olduğunca root/administrator olmadan çalışmalıdır.
- Ayrıcalık gerektiren ARP/raw socket özellikleri varsa neden gerektiği açıklanmalı ve güvenli alternatif sunulmalıdır.
- Ağ verisi varsayılan olarak yerel cihazda kalmalıdır.
- Kullanıcı geçmiş kayıtları ve dışa aktarma dosyaları üzerinde kontrol sahibi olmalıdır.
- Hatalı CIDR, aşırı büyük hedef aralığı ve geçersiz port listesi doğrulama aşamasında reddedilmelidir.
- Maksimum hedef sayısı ve eşzamanlılık için koruyucu limitler bulunmalıdır.

---

## 10. Dağıtım ve çalıştırma hedefleri

| Platform | Dağıtım biçimi | Öncelik |
|---|---|---|
| Arch Linux / CachyOS | PKGBUILD ve .pkg.tar.zst | P0 |
| Debian / Ubuntu | .deb | P1 |
| Diğer Linux dağıtımları | AppImage | P1 |
| Fedora | RPM | P2 |
| Windows | Kurulum paketi | P2 |
| macOS | .dmg | P3 |

Dağıtım ilkeleri:
- Temiz sistemde bağımlılıkların doğru tanımlanması.
- Uygulama simgesi, masaüstü girdisi ve sürüm metadata'sı.
- Kurulum, güncelleme ve kaldırma testleri.
- Debug/release yapılandırmalarının ayrılması.
- Sürüm paketlerinin CI tarafından üretilmesi ve mümkün olduğunda imzalanması.
- Linux paketlerinde runtime bağımlılıkları ve ping/ARP gereksinimlerinin belgelenmesi.

---

## 11. Kalite, test ve kabul ölçütleri

“Kusursuz” hedefi, her sürümde doğrulanan kalite kapıları anlamına gelir.

### Test katmanları

- **Unit tests:** CIDR parser, subnet hesaplama, model birleştirme, port aralığı doğrulama.
- **Integration tests:** Sahte/yerel test hedefleriyle discovery modülleri.
- **UI tests:** Başlangıç, sayfa geçişleri, tarama başlatma/durdurma ve hata durumları.
- **Platform tests:** Desteklenen işletim sistemlerinde ağ davranışı.
- **Packaging tests:** Kurulum, başlatma, güncelleme ve kaldırma.
- **Manual acceptance:** Farklı arayüzler, Wi-Fi/Ethernet, ICMP engelli cihazlar ve boş ağ koşulları.

### Her sürüm için kabul kriterleri

- Temiz derleme.
- Testlerin başarılı olması.
- Uygulamanın açılıp kapanması; çökme olmaması.
- Tarama iptalinin güvenilir çalışması.
- UI'nin tarama sırasında yanıt vermeye devam etmesi.
- Hatalı girdilerin güvenli biçimde reddedilmesi.
- Gerçek ağda yanlış kesinlikte cihaz durumu sunulmaması.
- README ve kullanıcı dokümantasyonunun güncel olması.
- Paketlerin temiz ortamda kurulup çalıştırılması.

Derlenmemiş veya CI'da doğrulanmamış bir özellik tamamlandı olarak işaretlenmemelidir.

---

## 12. Geliştirme yol haritası

### Phase 0 — Ürün temeli ve prototipin sağlamlaştırılması

- [x] Ürün yönü ve temel tasarım yaklaşımı belirlendi.
- [x] C++20 + Qt6 + CMake teknoloji yönü seçildi.
- [x] Dark Gold tema ve kontrollü altın vurgu yönü onaylandı.
- [x] Otomatik ağ algılama ve manuel CIDR hedefi belirlendi.
- [x] Mevcut prototipi derlemek ve hataları gidermek (Linux, Windows ve macOS CI derlemeleri + uygulama başlangıç testi).
- [x] CI iş akışını doğrulamak (Linux x64/ARM64, Windows x64/ARM64, macOS x64/ARM64 ve Debian apt tabanlı derleme/test).
- [x] Tarama/iptal/eşzamanlılık kodunu test etmek (enjeksiyonlu koordinatör testleri ve Linux süreç yaşam döngüsü testleri).
- [x] İlk katmanlı kaynak düzenine geçmek (`app`, `ui`, `core`, `discovery`, `platform`, `tests/unit`); daha derin controller/storage/export ayrıştırması ilgili fazlarda sürdürülecek.

### Phase 1 — Güvenilir temel keşif (P0)

- [x] Ağ arayüzü algılamasını sağlamlaştırmak (aktif/çalışan loopback olmayan IPv4 adaptörleri, kararlı seçim kimliği, desteklenen /20–/30 prefix filtresi ve otomatik CIDR; unit + CI smoke testleri).
- [x] CIDR ve hedef aralığı doğrulamasını testlerle güvenceye almak.
- [ ] ICMP keşfini platform bağımlılıklarıyla güvenilir hale getirmek (P0: Windows'ta yerel ICMP API ve gerçek hata/yanıtsız hedef ayrımı).
- [x] ICMP taraması sonrasında işletim sisteminin IPv4 ARP/komşu tablosundan MAC bilgisi zenginleştirmesi (Linux rtnetlink, Windows GetIpNetTable, macOS route table; CI'da salt-okunur cache smoke testi; aktif raw-ARP taraması değildir).
- [ ] Bağımsız aktif ARP probe modülünü tüm hedef platformlarda tamamlamak (Linux için arayüz kapsamı doğrulanan raw ARP ilk uygulaması eklendi; CAP_NET_RAW gerekir; Windows/macOS backend'leri ve gerçek ağ entegrasyon testleri bekliyor).
- [x] Ortak Device modelini oluşturmak.
- [x] Aynı IP'den gelen keşif bilgilerini birleştirmek.
- [x] Canlı sonuç tablosu ve gerçek ilerleme/iptal akışı (worker tabanlı hedef sayımı, sıralı ilerleme bildirimleri, GUI kuyruğuna aktarım ve iptal özeti).
- [x] Yanıt alınmayan hedefi kesin Offline saymamak; yalnızca doğrulanmış pozitif keşifte Reachable, kanıt yoksa Unknown tutmak (Offline çıkarımı için güvenilir kanıt modeli henüz yok).

### Phase 2 — Onaylanan ana arayüz

- [x] Ana pencere ve koyu tasarım sistemi (gömülü QSS, merkezi renk/piksel/font token'ları ve UI token testi).
- [x] Sol gezinme ve Overview dashboard (gerçek sayfa navigasyonu, veri tabanlı KPI alanları ve açık geliştirme durumları).
- [x] Devices tablosu: sıralama, filtreleme, arama (sayısal IPv4 sıralaması, tüm sütunlarda büyük/küçük harf duyarsız arama, Online/Unknown filtreleri ve UI testleri).
- [x] DevicesPage sunum sınırı (ayrı sayfa bileşeni, model/filtre, ayrıntı paneli, CSV ve UI regresyon testleri; kalan bakım işi P1 okunabilirlik iyileştirmesidir).
- [x] Device details paneli (Özet/Bağlantı/Portlar/Servisler/Geçmiş sekmeleri, yalnızca gözlemlenen veriler ve açık 'henüz taranmadı' durumları; UI regresyon testleri).
- [x] Scanner sayfası ve ilk kullanım akışı (adaptör seçimi, otomatik CIDR, timeout, tek tıkla Quick Scan ve Stop).
- [ ] Quick Scan / Full Scan / Port Scan / Custom profil modeli ve arayüzü (Quick Scan eylemi mevcut; formal profil sistemi henüz yok).
- [x] Loading, empty, error, partial-result ve completion durumları (gerçek ilerleme, iptal, hata, kısmi sonuç, tamamlandı ve sonuç bulunamadı akışları).
- [ ] Erişilebilirlik, ölçeklendirme ve klavye kullanımı (temel accessible name ve kısayollar var; yüksek DPI/dar pencere doğrulaması sürüyor).

### Phase 3 — Cihaz bilgilerini zenginleştirme

- [x] Reverse DNS (DiscoveryService içinde bounded async resolver, generation iptali, deduplication ve stale-result koruması; unit testleri + CI).
- [ ] MAC OUI/vendor verisi.
- [ ] TCP Connect port taraması.
- [ ] Port ve servis görünümü.
- [ ] Timeout, concurrency ve port kapsamı ayarları.
- [ ] Modül bazında hata ve kanıt bilgisi.

### Phase 4 — Geçmiş, dışa aktarma ve ağ haritası

- [x] CSV dışa aktarma (Devices görünümünde uygulanmış; aktif taramada tutarlı envanter snapshot'ı davranışı ayrıca korunmalı).
- [ ] JSON dışa aktarma.
- [ ] TXT raporu.
- [ ] Yerel tarama geçmişi.
- [ ] Tarama sonuçlarını yeniden açma.
- [ ] İki tarama arasında cihaz değişikliklerini karşılaştırma.
- [ ] Network Map görünümü.

### Phase 5 — İleri keşif

- [ ] UDP keşfi.
- [ ] Servis tespiti ve güvenli banner okuma.
- [ ] Gelişmiş özel tarama profilleri.
- [ ] Modül/eklenti genişletme arayüzünü değerlendirme.
- [ ] Büyük ağlarda performans ve bellek optimizasyonu.

### Phase 6 — Dağıtım ve platform genişletme

- [ ] Arch PKGBUILD.
- [ ] CachyOS üzerinde temiz kurulum ve kaldırma testi.
- [ ] Debian/Ubuntu paketi.
- [ ] AppImage.
- [ ] Fedora RPM.
- [ ] Windows paketi.
- [ ] macOS paketi.
- [ ] Sürümleme, changelog ve release otomasyonu.

### Phase 7 — Kararlı sürüm

- [ ] Kullanıcı dokümantasyonu ve yardım ekranları.
- [ ] Güvenlik ve gizlilik incelemesi.
- [ ] Desteklenen platformların temiz ortam testleri.
- [ ] Performans ve kullanılabilirlik değerlendirmesi.
- [ ] Sürüm adayı (RC) testleri.
- [ ] 1.0.0 kararlı sürüm.

---

## 13. Sürüm kapsamı önerisi

### 0.1.x — Teknik prototip
- Derlenebilir ve açılabilir temel Qt6 uygulaması.
- Otomatik arayüz algılama ve manuel CIDR.
- İlk ICMP tabanlı keşif.
- Hataların ve iptalin güvenilir yönetimi.

### 0.2.x — Yerel ağ keşfi
- ARP + ICMP.
- Ortak cihaz modeli.
- Canlı sonuçlar.
- Kullanılabilir Devices ekranı.

### 0.3.x — Kullanıcı deneyimi
- Onaylanan dashboard ve navigasyon.
- Cihaz ayrıntıları.
- Tarama profilleri.
- Filtreleme ve arama.

### 0.4.x — Zengin cihaz analizi
- Reverse DNS ve vendor.
- TCP port taraması.
- Servis/port detayları.

### 0.5.x — Veri ve görselleştirme
- Geçmiş.
- CSV/JSON/TXT.
- Network Map.
- Tarama karşılaştırma.

### 1.0.0 — Kararlı ürün
- Test edilmiş temel modüller.
- Belgelenmiş desteklenen platformlar.
- Paketleme ve CI.
- Kullanıcı deneyimi ve güvenlik kabul kriterleri karşılanmış.

Sürüm numaraları geliştirme sırasında değişebilir; kalite kapıları atlanmamalıdır.

---

## 14. Araştırma ve tasarım referansları

Bu yol haritasının ürün ve tasarım kararlarında kullanılan referanslar:

- Angry IP Scanner: https://angryip.org/
- Angry IP Scanner kaynak kodu: https://github.com/angryip/ipscan
- Fing: https://www.fing.com/
- Nmap: https://nmap.org/
- Zenmap dokümantasyonu: https://nmap.org/book/zenmap.html
- Qt Model/View Programming: https://doc.qt.io/qt-6/model-view-programming.html
- Qt Concurrent: https://doc.qt.io/qt-6/qtconcurrent-index.html
- Qt Network: https://doc.qt.io/qt-6/qtnetwork-index.html
- CMake dokümantasyonu: https://cmake.org/cmake/help/latest/

Bağlantılar geliştirme sırasında yeniden kontrol edilmelidir; API, platform ve lisans koşulları değişebilir.

---

## 15. Değişiklik yönetimi

- Bu belge ürün yönü için ana referanstır.
- Tasarım veya ürün kapsamındaki büyük değişiklikler roadmap.md üzerinde güncellenmelidir.
- Tamamlanan işler yalnızca kod, test ve mümkünse gerçek ortam doğrulaması yapıldıktan sonra işaretlenmelidir.
- Yeni özellikler mevcut mimariye ve kullanıcı deneyimi ilkelerine uygun olmalıdır.
- Özellik eklemek, temel tarama güvenilirliğini ve uygulama kararlılığını geriye atmamalıdır.
- Geliştirme doğrudan main dalında yürütülür; değişiklikler küçük ve doğrulanabilir tutulmalı, test edilmeden tamamlandı işaretlenmemelidir.

**Nihai hedef:** İlk açılışta anlaşılır, günlük kullanımda hızlı, ileri kullanımda güçlü, teknik olarak güvenilir ve bakımı sürdürülebilir bir LeoRadar.

## UI implementation roadmap (execution checklist)

The visual direction above is binding. The following stages are ordered to avoid building decorative pages disconnected from the discovery engine.

### UI-0 — Theme infrastructure (current execution focus)
- [ ] Verify the implemented ThemeManager in a real Qt build/CI run (application-wide stylesheet, QSettings persistence and unknown-ID fallback are implemented and covered by UI tests).
- [x] Keep Dark Gold as the only supported theme until another complete palette and QSS set exists.
- [ ] Validate resource loading, token resolution, fallback and preference persistence.
- [x] Move stylesheet application from individual windows to QApplication.
- [ ] Add a theme selector only when at least two complete themes are supported.

### UI-1 — UI shell and component system
- [x] Centralize color, typography, spacing and component tokens (Dark Gold palette, spacing/font tokens and modular QSS are centralized).
- [ ] Split MainWindow into shell/navigation/topbar/status components without changing behavior.
  - [x] Extract the accessible sidebar as `src/ui/shell/NavigationRail`, with a page-selection signal and dedicated UI tests.
  - [x] Extract the network selector and scan actions as `src/ui/shell/NetworkToolbar`.
  - [x] Extract progress and accessible scan status as `src/ui/shell/StatusFooter`.
- [ ] Extract Overview, Devices, Scanner and placeholder pages into separate page widgets.
  - [x] Extract Overview into `src/ui/pages/OverviewPage`, with an explicit scan-request signal and data-update API.
  - [x] Extract Scanner configuration into `src/ui/pages/ScannerPage`, exposing validated controls and explicit action signals.
- [ ] Implement reusable buttons, metric cards, status indicators, empty/error states and table conventions.
  - [x] Extract and test reusable metric cards and explicit placeholder pages.
- [ ] Validate minimum window size, keyboard navigation, accessibility and scaling (P3 release gate).

### UI-2 — Overview and live Devices

- [ ] Build data-backed KPI cards (discovered, online, unknown, open ports).
- [ ] Build sortable/filterable/searchable eight-column device table.
- [ ] Add live updates without duplicate rows.
- [ ] Add right-side device details panel and selection synchronization.
- [ ] Distinguish unknown/unqueried values from confirmed negative results.

### APP-1 — Device inventory application boundary

- [x] Move device inventory ownership and observation use cases behind `DeviceInventoryService`; keep `DeviceRegistry` as the core data structure (validated merges, value-based lookup/snapshots and reset are covered by tests; Linux/Windows/macOS x64/ARM64 build and CTest matrix passed).

### UI-3 — Scanner experience
- [x] Extract scan lifecycle into `src/application/ScanController` (injected tests cover request/environment validation, environment-check and worker exceptions, result/progress delivery, completion, concurrent starts and cancellation; six-platform build and CTest matrix passed).
- [x] Move reverse-DNS lookup behind a bounded application discovery service; preserve scan-generation cancellation and avoid unbounded resolver work (injected tests cover an eight-lookup cap, 4096-entry queue ceiling, queue draining, deduplication, active lookup abortion and stale-result rejection; six-platform build and CTest matrix passed).
- [ ] Move adapter context and scan lifecycle into a clear Scanner workflow while retaining one-click Quick Scan (P1: MainWindow koordinasyonunu application katmanına taşı; Quick Scan davranışını koru).
- [ ] Add scan profile model and explain each profile's methods and impact.
- [ ] Add elapsed time, truthful progress, warnings, cancellation and completion summary.
- [ ] Add advanced target controls only as a separate advanced flow.

### UI-4 — Network Map
- [ ] Add a scalable node view based on real discovered-device data.
- [ ] Synchronize selection with Devices.
- [ ] Mark gateway only when confirmed; do not infer physical links.

### UI-5 — History and Settings
- [ ] Implement local scan snapshots before presenting History as functional.
- [ ] Add reopen/compare after persistence schema and migration tests exist.
- [ ] Add settings only when each control is connected to runtime behavior.

### UI-6 — Polish and release readiness
- [ ] Complete UI/integration lifecycle coverage for repeated scans, close-during-scan, simultaneous callbacks, duplicate observation aggregation and probe-originated cancellation (P0).
- [ ] Verify accessibility, high-DPI scaling, narrow layouts and long text.
- [ ] Capture real application screenshots on Linux and compare against this specification.
- [ ] Update README/release screenshots only after the UI is actually shipped.

**Definition of done:** a checkbox is marked complete only after implementation and verification. A placeholder page is not a completed feature. All work continues directly on `main`; no feature branch is created.
