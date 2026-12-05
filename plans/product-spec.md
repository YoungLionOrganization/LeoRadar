# LeoRadar — Ürün Gereksinimleri

> Bu belge LeoRadar'ın ne olduğunu, kullanıcıya hangi değeri sunduğunu ve ürünün nasıl davranması gerektiğini tanımlar. Günlük görev listesi veya uygulama ilerleme çizelgesi değildir.

## 1. Ürün tanımı

LeoRadar, kullanıcının sahibi olduğu veya tarama izni bulunan yerel ağları keşfetmek, ağdaki cihazları anlaşılır biçimde tanımlamak ve gözlemlenebilir teknik bilgileri tek bir masaüstü uygulamasında sunmak için geliştirilen açık kaynaklı bir ağ keşif ve analiz aracıdır.

Ürün; Angry IP Scanner'ın tarama esnekliğinden, Fing'in anlaşılır cihaz sunumundan ve Nmap/Zenmap'in tekrarlanabilir teknik analiz yaklaşımından ilham alır. Bu ürünlerin markası, görsel dili veya arayüzü kopyalanmaz.

**Temel ürün vaadi:** İlk kullanımda kolay keşif; ihtiyaç duyulduğunda ayrıntılı, kanıta dayalı ağ analizi.

## 2. Hedef kullanıcılar

- Ev veya küçük ofis ağındaki cihazları görmek isteyen kullanıcılar.
- Linux kullanıcıları ve sistem yöneticileri.
- Yerel ağ sorunlarını araştıran teknik kullanıcılar.
- İleri aşamalarda port, servis ve cihaz değişikliklerini incelemek isteyen ağ meraklıları.

Arayüz başlangıç seviyesindeki kullanıcıyı gereksiz teknik ayrıntıyla karşılamamalı; teknik kullanıcıların ihtiyaç duyduğu kanıt ve ayrıntılara da erişim sağlamalıdır.

## 3. Ürün ilkeleri

1. **Kolay başlangıç:** Kullanıcı uygun ağ arayüzünü seçip mümkün olduğunca az adımla temel tarama başlatabilmelidir.
2. **Doğru keşif:** Tek bir yönteme, özellikle yalnızca ICMP yanıtına bağımlı olunmamalıdır.
3. **Kanıta dayalı sonuç:** Gözlem, çıkarım, eksik bilgi ve doğrulanmış durum birbirinden ayrılmalıdır.
4. **Canlı geri bildirim:** Tarama sonuçları işlem sürerken gösterilmeli, yeni gözlemler mevcut cihaz kaydını zenginleştirmelidir.
5. **Kullanıcı kontrolü:** Hedef, yöntem, kapsam ve olası ağ etkisi kullanıcıdan saklanmamalıdır.
6. **Sade sunum:** Temel kullanım anlaşılır olmalı; gelişmiş ayrıntılar ihtiyaç duyulduğunda açılmalıdır.
7. **Güvenilirlik:** İptal, zaman aşımı, ağ değişikliği, kısmi sonuç ve hata durumları kontrollü ele alınmalıdır.
8. **Yerel gizlilik:** Ağ envanteri ve tarama geçmişi varsayılan olarak kullanıcının cihazında kalmalıdır.
9. **Sürdürülebilirlik:** Özellikler ortak veri modeli ve belirgin sorumluluk sınırları üzerine kurulmalıdır.

## 4. Temel kullanıcı deneyimi

### 4.1 Ana uygulama yapısı

Uygulama; genel bakış, cihaz envanteri, çalışma alanı/canlı izleme, tarama, geçmiş ve ayarlar gibi anlaşılır bölümlere sahip olmalıdır. Gezinme tutarlı olmalı; kullanıcı hangi ağ ve tarama bağlamında olduğunu her zaman anlayabilmelidir.

Ana pencerenin ortak öğeleri:
- Uygulama kimliği ve mevcut sayfa bağlamı.
- Kullanılabilir ağ arayüzü seçimi ve ilgili tarama eylemleri.
- Seçili bölümün ana çalışma alanı.
- Gerektiğinde seçili cihaz veya tarama için bağlamsal ayrıntılar.
- Tarama/izleme durumu, ilerleme ve uyarılar için durum alanı.

Henüz gerçek veriye bağlı olmayan bölümler açıkça geliştirme aşamasında olduğunu belirtmeli; sahte ölçüm veya çalışmayan kontrol göstermemelidir.

### 4.2 Overview

Overview, ağın ve son tarama/izleme durumunun kısa özetini sunar. Keşfedilen cihaz, erişilebilir cihaz, belirsiz durumdaki cihaz ve port gibi metrikler yalnızca ilgili veri gerçekten mevcutsa gösterilmelidir. İlk tarama öncesinde bilinmeyen değerler sıfırmış gibi sunulmamalıdır.

### 4.3 Devices

Devices, cihaz envanterinin temel tablosudur. Cihazlar IP, hostname, MAC, üretici, durum, gecikme, port ve servis gibi mevcut verilere göre incelenebilir.

- Arama IP, hostname, MAC ve üretici alanlarını kapsamalıdır.
- Filtreleme ve sıralama gerçek veri tipleri ve anlamlı durumlar üzerinden çalışmalıdır.
- Yeni gözlemler aynı cihaz kaydını güncellemeli; yinelenen satır oluşturmamalıdır.
- Eksik veya henüz sorgulanmamış bilgi açıkça ayırt edilmelidir.
- Cihaz seçimi ayrıntı görünümünü açmalı ve diğer ilgili görünümlerle tutarlı kalmalıdır.
- CSV dışa aktarma gibi işlemler gösterilen verinin tutarlı bir anlık görüntüsünü kullanmalıdır.

### 4.4 Cihaz ayrıntıları

Cihaz ayrıntıları; genel kimlik, bağlantı/erişilebilirlik gözlemleri, portlar, servisler ve geçmiş gibi alanları kapsayabilir. Bir bölümün verisi henüz toplanmadıysa bu durum açıkça belirtilmeli; tahminler kesin bilgi gibi gösterilmemelidir.

### 4.5 Scanner ve tarama akışı

İlk kullanımda aktif ve kullanılabilir IPv4 ağ arayüzleri otomatik algılanmalıdır. Normal kullanımda seçilen arayüzün yerel ağı otomatik belirlenmeli ve tek eylemle Quick Scan başlatılabilmelidir. Otomatik algılama başarısızsa neden açıklanmalı ve uygun manuel hedef seçimi sunulmalıdır.

Tarama profillerinin ürün yönü:
- **Quick Scan:** Yerel ağda düşük etkili temel cihaz keşfi.
- **Full Scan:** Kullanıcının seçtiği kapsamda daha geniş bilgi toplama.
- **Port Scan:** Açıkça seçilen hedef ve port kapsamının incelenmesi.
- **Custom:** Deneyimli kullanıcıya yöntem ve kaynak sınırlarını kontrol etme olanağı.

Bir profil sunulduğunda hangi yöntemleri, hedefi ve olası etkiyi içerdiği anlaşılır olmalıdır. Formal profil sistemi tamamlanana kadar mevcut Quick Scan davranışı temel akış olarak korunur.

Tarama sırasında kullanıcı sonuçları inceleyebilmeli, ilerleme gerçek iş miktarı biliniyorsa sayısal gösterilmeli ve tarama güvenilir biçimde durdurulabilmelidir. Tamamlandı, kısmen tamamlandı, iptal edildi ve hata durumları birbirinden ayrılmalıdır.

### 4.6 Workspace ve canlı izleme

Canlı izleme, Workspace/Çalışma Alanı içinde yer alır. Kullanıcı ağdaki cihazların durumunu ve zaman içindeki değişimleri devam eden bir oturum üzerinden takip edebilmelidir.

Aynı canlı veri farklı görünümlerle sunulabilmelidir. Görünüm değiştirmek tarama oturumunu veya cihaz verisini sıfırlamamalıdır. İlk görünüm router merkezli ağ topolojisidir; sade liste ve gelecekteki görünümler de aynı veri kaynağını kullanmalıdır.

Canlı izleme davranışları ve görsel kararların ayrıntılı, kalıcı kaydı [livemonitor.md](livemonitor.md) belgesindedir.

### 4.7 Network Map ve topoloji

Ağ haritası ve topoloji, gözlemlenmiş ilişkileri anlaşılır biçimde sunmalıdır. Aynı alt ağda bulunmak tek başına fiziksel bağlantı kanıtı değildir. Gateway yalnızca doğrulanmışsa gateway olarak gösterilmelidir. Fiziksel konum veya kablo bağlantısı gibi iddialar gerçek ve yeterli kanıt olmadan üretilmemelidir.

### 4.8 History

Geçmiş, önceki tarama denemelerini kapsamı, zamanı, profili ve sonuçlarıyla yerel olarak saklayabilmelidir. Tamamlanmış ve kısmi/iptal edilmiş denemelerin niteliği korunmalıdır. Sonuçları yeniden açma ve aynı kapsamlı taramaları karşılaştırma, veri tutarlılığı güvenceye alındığında sunulmalıdır. Saklama ve silme kullanıcı kontrolünde olmalıdır.

### 4.9 Settings

Ayarlar yalnızca gerçek davranışa bağlı kontroller içermelidir. Ağ arayüzü, tarama profili, zaman aşımı, eşzamanlılık, görünüm tercihleri, dışa aktarma ve geçmiş saklama gibi seçenekler ürün olgunlaştıkça sunulabilir. Tema seçenekleri yalnızca tamamlanmış ve test edilmiş tema desteği olduğunda gösterilmelidir.

## 5. Keşif ve analiz kapsamı

Keşif yöntemleri ortak cihaz/kanıt modeline katkı sağlamalıdır. Ürünün işlevsel kapsamı zaman içinde şu yetenekleri içerebilir:

- Ağ arayüzü, IPv4 adresi, prefix ve yönlendirme bilgisi keşfi.
- CIDR ve hedef kapsamı doğrulaması.
- ICMP erişilebilirlik ve gecikme gözlemi.
- Yerel ağ komşu tablosu ve uygun koşullarda aktif ARP keşfi.
- Reverse DNS ve MAC OUI üretici tahmini.
- Açıkça seçilen kapsamda TCP bağlantı taraması.
- Sınırlı ve kontrollü UDP keşfi.
- Servis/protokol tanımlama.
- Önceki taramalarla cihaz değişikliklerini karşılaştırma.

Bu yetenekler aynı anda varmış gibi sunulmamalıdır. Her yöntem kendi sınırlarını, başarısızlıklarını ve kanıt kaynağını açıklamalıdır. ICMP yanıtı alınmaması tek başına cihazın çevrimdışı olduğunu kanıtlamaz. Komşu önbelleğindeki MAC kaydı da cihazın o anda erişilebilir olduğunu kanıtlamaz.

## 6. Veri, gizlilik ve güvenlik

- Varsayılan kullanım, kullanıcının sahip olduğu veya tarama izni bulunan yerel ağlarla sınırlıdır.
- Kullanıcı tarama hedefini ve kapsamını görebilmelidir.
- Port ve daha ileri analizler açık kullanıcı seçimi gerektirmelidir.
- Büyük hedef aralıkları, geçersiz CIDR ve port kapsamları güvenli biçimde doğrulanmalıdır.
- Eşzamanlılık, zaman aşımı ve kaynak kullanımı sınırlandırılmalıdır.
- Temel keşif mümkün olduğunda root/administrator yetkisi olmadan çalışmalıdır.
- Ayrıcalık gerektiren özellikler nedenini açıklamalı ve mümkünse alternatif sunmalıdır.
- Ağ verisi varsayılan olarak yerel kalmalı; kullanıcı onayı olmadan dış servise gönderilmemelidir.
- Geçmiş ve dışa aktarma verileri kullanıcının kontrolünde olmalıdır.

## 7. Platform ve ürün niteliği

Teknoloji yönü C++20, Qt 6 Widgets ve CMake'tir. Birincil kullanım odağı Linux masaüstüdür; Arch Linux/CachyOS önemli hedef ortamlar arasındadır. Windows ve macOS desteği, her platformun ağ API'leri, izinleri, paketleme ve gerçek cihaz doğrulamasıyla birlikte ele alınır.

Uygulama açık kaynaklıdır ve GNU GPL v3 lisansını kullanır. Paket veya platform desteği, yalnızca derleme değil temiz kurulum, çalıştırma ve temel kullanım doğrulandığında destekleniyor kabul edilmelidir.

## 8. Tasarım ve teknik referanslar

Ürün gereksinimleri diğer belgelerle birlikte okunmalıdır:
- Canlı izleme deneyimi: [livemonitor.md](livemonitor.md)
- Mimari ve kod sorumlulukları: [architecture.md](../docs/architecture.md)
- Görsel dil ve bileşen kuralları: [design-system.md](../docs/design-system.md)
- Test yaklaşımı ve doğrulama: [testing.md](../docs/testing.md)
- Yayın doğrulama koşulları: [release-checklist.md](../docs/release-checklist.md)

**Bu belge ürünün hedef davranışını tanımlar; bir gereksinimin burada yazılı olması, özelliğin mevcut sürümde uygulandığı anlamına gelmez.**
