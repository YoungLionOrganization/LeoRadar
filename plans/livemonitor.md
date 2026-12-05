# LeoRadar — Canlı İzleme Tasarım Planı

> **Belge durumu:** Tasarım çalışması — ilk kararlar kaydedildi, ayrıntılar birlikte netleştirilecek  
> **İlgili yürütme belgesi:** [`roadmap.md`](roadmap.md)  
> **Kapsam:** Çalışma Alanı içindeki canlı izleme deneyimi, görselleştirmeler ve bunları destekleyecek mimari

Bu belge canlı izleme özelliğinin kullanıcı deneyimini, görsel davranışlarını, kullanıcı kontrollerini ve hedef yazılım mimarisini tanımlar. Buradaki fikirler tasarım kararı veya öneri olarak açıkça ayrıştırılır. Henüz uygulanmamış özellikler tamamlanmış kabul edilmez.

---

## 1. Ürün hedefi

Canlı izleme, kullanıcıya ağındaki cihazların güncel durumunu sade, anlaşılır ve mümkün olduğunca görsel bir şekilde takip etme imkânı vermelidir.

Hedef yalnızca cihazları tekrar tekrar taramak değildir. Kullanıcı:
- Ağda hangi cihazların görüldüğünü,
- Hangi cihazların erişilebilir olduğunu,
- Cihazların durumunun zaman içinde nasıl değiştiğini,
- Görselleştirmede cihazların ve bağlantıların neyi temsil ettiğini

kolayca anlayabilmelidir.

Canlı izleme arayüzü **Çalışma Alanı (Workspace)** bölümünde yer alacaktır. İzlemeyi başlatma, durdurma ve temel durum bilgileri bu deneyimin doğal bir parçası olmalıdır.

## 2. Temel ürün kararları

### 2.1 Birden fazla görselleştirme

Canlı izleme tek bir harita tasarımına bağlı olmayacaktır. Kullanıcı, aynı canlı ağ verisini farklı sunum biçimleriyle görüntüleyebilmelidir.

İlk geliştirilecek görünüm **router merkezli ağ topolojisi görünümüdür**. Bu, seçeneklerden yalnızca biridir; gelecekte başka görünümler eklenebilmelidir.

İlk görünüm seçenekleri için yön:
- **Ağ topolojisi:** Cihazların ağ ilişkilerini görsel bir haritada gösterir.
- **Liste:** Cihazları sade, taranabilir bir listede gösterir.
- **Gelecekteki görünümler:** Kullanıcı ihtiyaçları ve tasarım çalışması sonucunda belirlenecek diğer sunumlar.

Bu liste nihai görünüm kataloğu değildir.

### 2.2 Aynı veri, farklı sunum

Görünüm değiştirildiğinde canlı izleme oturumu, tarama durumu ve cihaz verisi sıfırlanmamalıdır. Görünümler aynı güncel izleme verisini kullanmalıdır.

Kullanıcının seçtiği görünüm tercihi uygun şekilde hatırlanabilir; kalıcılık davranışı daha sonra kesinleştirilecektir.

## 3. İlk görünüm: Router merkezli ağ topolojisi

### 3.1 Genel düzen

**Ana görsel hedef (kullanıcının tarif ettiği model):** Router merkezde bir güneş gibi durur; ağdaki cihazlar bu merkezin çevresine dağıtılır. Router ile cihazlar arasındaki çizgiler canlı görünümün temel görsel öğesidir. Bir cihaz çevrimdışı olduğunda o cihaza ait aktif çizgi kopar/pasifleşir; cihaz çevrimdışı cihazları gösterme tercihi açıksa haritada kalır, kapalıysa görünümden gizlenir. Cihaz yeniden erişilebilir olduğunda durumu ve çizgisi tekrar güncellenir. Bu davranış, görsel tasarımın ana referansıdır; sonraki ayrıntılar bu hedefle tutarlı olmalıdır.

- Router veya doğrulanmış varsayılan ağ geçidi haritanın merkezinde, görsel bir odak noktası olarak gösterilir.
- Ağda gözlemlenen cihazlar bu merkez çevresinde dengeli ve otomatik biçimde yerleştirilir.
- Cihazlar ile merkez arasındaki bağlantılar çizgilerle gösterilir.
- Görünüm yeni cihazlar algılandığında canlı biçimde güncellenir.
- Yerleşim, küçük güncellemelerde gereksiz yere baştan düzenlenmemeli; cihazların konumları mümkün olduğunca kararlı kalmalıdır.
- Kullanıcı cihaz seçebilmeli ve cihaz ayrıntılarına ulaşabilmelidir.

**Önemli doğruluk ilkesi:** Bir cihazın aynı yerel ağa ait olması, tek başına fiziksel olarak doğrudan router'a bağlı olduğunu kanıtlamaz. Görseldeki çizgiler gerçek bağlantı kanıtı değilse, bunlar fiziksel kablo bağlantısı gibi sunulmamalı; mantıksal ağ üyeliği veya gözlemlenen ilişki olarak açıklanmalıdır.

### 3.2 Router'ın belirlenmesi

Merkez düğüm mümkün olduğunda seçili ağ arayüzü ve ağ rotalarından doğrulanan varsayılan ağ geçidine dayanmalıdır.

- Ağ geçidi kesin belirlenemiyorsa uygulama rastgele bir cihazı router olarak göstermemelidir.
- Birden fazla varsayılan rota veya birden fazla ağ arayüzü varsa belirsizlik doğru şekilde ele alınmalıdır.
- Kullanıcıya merkez düğümün hangi kanıta göre belirlendiği anlaşılır biçimde sunulmalıdır.

### 3.3 Bağlantı çizgileri ve animasyon

- Aktif olduğu doğrulanan ilişkiler görsel bağlantı çizgileriyle gösterilir.
- Hareketli/animasyonlu çizgiler veri akışının kanıtıymış gibi yorumlanmamalıdır; bunlar canlılık ve yön hissi veren görsel bir anlatım olabilir.
- Animasyonlar dikkat dağıtmayacak kadar ölçülü olmalı; performans ve erişilebilirlik gözetilmelidir.
- Animasyonları kapatmak için kullanıcı kontrolü düşünülmelidir.
- Kanıtı zayıf veya yalnızca mantıksal olan bağlantılar, doğrulanmış fiziksel bağlantılardan görsel olarak ayırt edilmelidir.

### 3.4 Cihaz durumları ve bağlantı kaybı

- Yeni algılanan cihazlar anlaşılır bir geçişle görünür hâle gelebilir.
- Erişilebilirliği kaybolan cihazın aktif bağlantı çizgisi kopmuş veya pasif duruma geçmiş olarak gösterilebilir.
- Çevrimdışı cihazlar kullanıcı tercihine göre haritada tutulabilir veya gizlenebilir.
- Gizleme, cihazın envanterden veya geçmişten silinmesi anlamına gelmemelidir.
- Cihaz yeniden erişilebilir olduğunda görünümü güncellenmeli ve bağlantı gösterimi yeniden kurulmalıdır.
- Kısa süreli paket kaybı veya tek başarısız kontrol, cihazın kesin olarak çevrimdışı ilan edilmesine yol açmamalıdır.

Çevrimdışı durumun hangi eşik, tekrar sayısı ve zaman penceresiyle belirleneceği teknik tasarım ve test aşamasında kararlaştırılacaktır.

## 4. Kullanıcı kontrolleri

İlk tasarımda değerlendirilmesi gereken kontroller:

- Canlı izlemeyi başlatma ve durdurma.
- Görselleştirme türünü değiştirme.
- Çevrimdışı cihazları gösterme/gizleme.
- Bağlantı animasyonlarını açma/kapatma.
- Cihaz arama ve filtreleme.
- Bir cihaz seçerek ayrıntılarını görüntüleme.
- İzleme durumu, son güncelleme ve tarama/yenileme bilgisini görme.

Kontroller mümkün olduğunca görünümün üst kısmında veya kolay erişilebilir bir araç çubuğunda bulunmalı; temel kullanım gereksiz menülere saklanmamalıdır. Nihai yerleşim ayrıca tasarlanacaktır.

## 5. Kullanıcı deneyimi ilkeleri

1. **Sadelik:** İlk bakışta ağın genel durumu anlaşılmalıdır.
2. **Doğruluk:** Gözlem, tahmin ve doğrulanmış bağlantı birbirinden ayrılmalıdır.
3. **Tutarlılık:** Görünüm değişse de cihaz durumları ve izleme oturumu aynı kalmalıdır.
4. **Kararlılık:** Her tarama turunda harita gereksiz yere sıçramamalı veya tamamen yeniden düzenlenmemelidir.
5. **Kontrol:** Kullanıcı çevrimdışı cihazlar ve animasyonlar gibi sunum tercihlerini yönetebilmelidir.
6. **Erişilebilirlik:** Renk tek başına durum göstergesi olmamalı; metin/ikon ve uygun kontrast kullanılmalıdır.
7. **Performans:** Çok sayıda cihazda animasyonlar ve görsel güncellemeler arayüzü kilitlememelidir.
8. **Şeffaflık:** İzleme durduğunda, tarama başarısız olduğunda veya veri eski kaldığında kullanıcı bunu anlayabilmelidir.

## 6. Hedef mimari ilkeleri

Mevcut uygulamada canlı izleme zamanlayıcısı ve orkestrasyonunun bir bölümü `MainWindow` içinde; cihaz envanteri `DeviceInventoryService` içinde; ağ haritası ve topoloji sunumu ise `NetworkMapPage` içinde bulunmaktadır. `NetworkTopology` modeli de mevcuttur.

Yeni deneyim için mimarinin sorumlulukları daha belirgin hâle getirilmelidir. Bu bölüm hedef yönü tarif eder; sınıf ve dosya adları kod incelemesi ve tasarım sırasında kesinleştirilecektir.

### 6.1 Canlı izleme yönetimi

Canlı izleme oturumunun başlatılması, durdurulması, zamanlanması, yenileme aralığı ve oturum durumu arayüz sayfasının çizim sorumluluğundan ayrılmalıdır.

`MainWindow` mümkün olduğunca uygulama bileşenlerini bir araya getiren ve sayfalar arası gezinmeyi yöneten ince bir koordinatör olmalıdır; canlı izleme iş mantığının tamamını taşımamalıdır.

### 6.2 Ortak canlı ağ verisi

Görünümler, birbirinden bağımsız kopyalar veya ayrı tarama süreçleri yerine ortak ve tutarlı bir cihaz/izleme veri kaynağını kullanmalıdır.

Veri modeli en azından şu kavramları birbirinden ayırabilmelidir:
- Cihaz kimliği ve envanter bilgileri.
- Güncel erişilebilirlik/liveness değerlendirmesi.
- Gözlemlerin kaynağı ve zamanı.
- Ağ geçidi ve topoloji ilişkileri.
- Eski veya geçmiş gözlemler.

DNS, üretici bilgisi veya eski komşu önbelleği gibi tek başına canlılık kanıtı olmayan veriler cihazın hâlen erişilebilir olduğunu göstermemelidir.

### 6.3 Görselleştirme katmanı

Görünümler ortak veri modelinin sunum katmanları olmalıdır. Ağ topolojisi, liste ve gelecekteki görünümler birbirinden ayrılmış bileşenler olarak tasarlanmalıdır.

Yeni bir görünüm eklemek:
- Tarama altyapısının yeniden yazılmasını,
- Cihaz envanterinin çoğaltılmasını,
- Canlı izleme oturumunun yeniden başlatılmasını

gerektirmemelidir.

Gereksiz karmaşıklık oluşturan bir eklenti sistemi kurmak yerine, ihtiyaçları karşılayan basit ve genişletilebilir bir görünüm arayüzü tercih edilmelidir.

### 6.4 Mevcut ağ haritasıyla ilişki

Mevcut `NetworkMapPage` ve `NetworkTopology` kodu yeniden kullanılma potansiyeline sahiptir. Ancak mevcut genel ağ haritası ile yeni canlı izleme deneyiminin sorumlulukları aynı değildir.

Kod incelemesi sonucunda:
- Hangi model ve çizim bileşenlerinin yeniden kullanılacağı,
- Hangilerinin ayrıştırılacağı,
- Mevcut ağ haritasının bağımsız işlevlerinin nasıl korunacağı

belirlenmelidir. Sırf yeni tasarım için çalışan mevcut özellikler kaldırılmamalı veya gereksiz yere baştan yazılmamalıdır.

## 7. Veri doğruluğu ve hata durumları

Canlı topoloji, eksik veya eski veriyi kesin gerçek gibi göstermemelidir.

Özellikle şu durumlar tasarım ve test kapsamına alınmalıdır:
- Tarama tamamlanmadan iptal edilirse cihazlar yanlışlıkla çevrimdışı sayılmamalı.
- Kısmi veya başarısız tarama, önceki geçerli gözlemleri topluca geçersiz kılmamalı.
- IP adresi başka bir cihaza geçtiğinde eski cihaz kimliği yanlışlıkla yeni cihaza aktarılmamalı.
- Gecikmeli DNS/ARP/komşu gözlemleri güncel erişilebilirlik kanıtı olarak değerlendirilmemeli.
- Ağ arayüzü, rota veya ağ geçidi değiştiğinde önceki ağın bağlamı yeni izlemeye taşınmamalı.
- Bir cihazın görünümden gizlenmesi envanter verisini silmemeli.

## 8. Performans ve ölçeklenebilirlik

- Görsel güncellemeler mümkün olduğunca değişen cihaz ve ilişkilerle sınırlı tutulmalıdır.
- Her küçük veri güncellemesinde tüm grafik sahnesini silip yeniden oluşturmak varsayılan yaklaşım olmamalıdır.
- Çok sayıda cihazda yerleşim, çizim ve animasyon maliyeti ölçülmelidir.
- Animasyonlar kapatıldığında veya pencere görünür olmadığında gereksiz iş yapılmamalıdır.
- Küçük, orta ve büyük ağ senaryoları için performans hedefleri ölçüm yapıldıktan sonra tanımlanmalıdır.

## 9. Tasarım ve geliştirme aşamaları

Bu aşamalar tasarımın önerilen çalışma sırasıdır; uygulama takvimi ve teknik görevler `roadmap.md` ile uyumlu tutulacaktır.

1. **Deneyimi netleştirme:** Çalışma Alanı yerleşimi, izleme kontrolleri, görünüm seçici ve durum göstergeleri.
2. **Görünüm kataloğu:** İlk sürümde sunulacak görünümleri ve sonraki adayları belirleme.
3. **Topoloji görünümü ayrıntıları:** Router belirleme, cihaz yerleşimi, bağlantı çizgileri, animasyon ve çevrimdışı cihaz davranışı.
4. **Mimari tasarım:** Canlı izleme yönetimi, ortak veri modeli ve bağımsız görselleştirme bileşenlerinin sorumluluklarını kesinleştirme.
5. **Geçiş ve uyumluluk:** Mevcut harita, envanter, geçmiş ve tarama işlevlerini koruyarak aşamalı geçiş planı.
6. **Kalite ölçütleri:** Durum doğruluğu, kesintili ağ, ağ değişimi, büyük envanter, erişilebilirlik ve performans testleri.
7. **Uygulama:** Tasarım ve mimari onaylandıktan sonra roadmap önceliklerine uygun geliştirme.

## 10. Henüz kararlaştırılmamış konular

Aşağıdaki konular tasarım görüşmelerinde netleştirilecektir; bu belge şu aşamada bunlar için varsayılan karar dayatmaz:

- İlk sürümde topoloji ve liste dışında hangi görünümlerin bulunacağı.
- Görünüm seçicinin konumu ve biçimi.
- Router merkezli haritanın kesin yerleşim algoritması.
- Kullanıcının cihazları elle taşıyıp taşıyamayacağı ve konumların kaydedilip kaydedilmeyeceği.
- Çevrimdışı cihazların haritada ne kadar süre tutulacağı.
- Çevrimdışı kararının eşikleri ve güven seviyesi.
- Animasyonun görsel dili, hızı ve varsayılan ayarı.
- Cihaz düğümlerinde ilk bakışta gösterilecek bilgiler.
- Mobil/çok küçük pencere boyutlarında davranış.
- Görünüm tercihleri ve izleme ayarlarının kalıcılığı.


## 11. Tasarım kararlarını kaydetme ve çalışma yöntemi

Bu belge, canlı izleme tasarımının ortak ve kalıcı referansıdır. Tasarım görüşmelerinde alınan kararlar yalnızca sohbet içinde bırakılmamalı; bu dosyaya işlenmelidir. Bunun amacı hem ürün kararlarının hem de çalışmanın hangi aşamada olduğunun zaman içinde kaybolmasını önlemektir.

Her tasarım adımında gerektiğinde şu bilgiler kaydedilmelidir:

- **Karar:** Üzerinde uzlaşılan davranış veya tasarım tercihi.
- **Gerekçe:** Bu kararın neden alındığı ve hangi kullanıcı ihtiyacını karşıladığı.
- **Kapsam:** Hangi ekranı, görünümü, bileşeni veya davranışı etkilediği.
- **Açık konu:** Henüz karara bağlanmamış ayrıntılar ve cevap bekleyen sorular.
- **Alternatifler:** Değerlendirilen fakat seçilmeyen yaklaşımlar ve seçim nedeni.
- **İlerleme durumu:** Tasarım aşamasında, onaylandı, uygulama bekliyor, uygulandı veya doğrulandı gibi açık bir durum.

Çalışma kuralları:

1. Önceki kararlar, kullanıcı açıkça değiştirmedikçe geçerliliğini korur.
2. Belirsiz bir konu kesinleşmiş karar gibi yazılmaz; açık konu olarak tutulur.
3. Yeni bir karar eski kararla çelişiyorsa değişiklik ve gerekçesi belgede açıkça belirtilir.
4. Tasarım görüşmesinde yeni bir karar veya önemli netleştirme yapıldığında bu dosya güncellenir ve değişiklik doğrulanır.
5. Kodda yapılan uygulama, tasarım kararının kendisiyle karıştırılmaz; tasarım durumu ve uygulama durumu ayrı izlenir.
6. Bu dosya ile `roadmap.md` farklı amaçlara hizmet eder: bu dosya canlı izleme ürün/tasarım/mimari hedefini, roadmap ise projenin genel önceliklerini ve yürütme sırasını tutar.
7. Sohbet geçmişi tek kayıt kaynağı kabul edilmez. Devam eden çalışmaya başlamadan önce ilgili plan dosyası okunur; yeni kararlar tekrar bu dosyaya işlenir.

**Unutulmaması gereken ana ilke:** Her adımın yazılı kaydı tutulur; böylece kullanıcı ve geliştirme sürecine yardımcı olan asistan aynı hedef, kararlar ve mevcut ilerleme üzerinden devam eder.

---

## 12. Kapsam dışı ve değişiklik disiplini

- Bu belge tek başına kod değişikliği veya özellik tamamlanması anlamına gelmez.
- Tasarım netleşmeden büyük mimari yeniden yazım yapılmamalıdır.
- Mevcut işlevler, kullanıcı onayı ve teknik gerekçe olmadan kaldırılmamalıdır.
- İlgisiz refactor veya yeni özellikler bu çalışmaya eklenmemelidir.
- Her mimari değişiklik doğruluk, test edilebilirlik, performans ve bakım kolaylığı gerekçesiyle açıklanmalıdır.

**Temel yön:** Önce kullanıcı deneyimini ve davranışları netleştir; ardından bunları destekleyen en sade, test edilebilir ve genişletilebilir mimariyi oluştur.

---

## 13. Canlı İzleme ekranı sadeleştirme ve tam ekran deneyimi

**Durum:** Tasarım kararı onaylandı; uygulama bekliyor.

### 13.1 Amaç

Sol gezinme menüsündeki mevcut **“Çalışma Alanı”** bölümü **“Canlı İzleme”** olarak adlandırılmalıdır. Bu bölüme girildiğinde kullanıcı doğrudan canlı ağ topolojisini izleyebileceği, grafik merkezli ve sade bir ekrana ulaşmalıdır.

Canlı İzleme, genel amaçlı bir çalışma alanı veya çok sayıda kontrol kartı içeren bir yönetim paneli gibi sunulmamalıdır. Ana odak, yerel ağdaki cihazların görsel topolojisi ve bu topolojide gerçekleşen canlı değişikliklerdir.

### 13.2 Normal ekran düzeni

- Topoloji grafiği sayfanın ana bileşeni olmalı ve kullanılabilir alanın büyük bölümünü kaplamalıdır.
- Ağ arayüzü seçimi ve izlemeyi başlatma/durdurma gibi gerekli kontroller küçük, sade bir üst kontrol alanında tutulmalıdır.
- Oturum durumu, tur sayısı ve son tarama gibi bilgiler grafiğin alanını daraltan büyük kartlar yerine kompakt biçimde sunulmalıdır.
- Ayrı ve sürekli görünür büyük açıklama metinleri kaldırılmalıdır.
- Cihaz ayrıntıları yalnızca bir cihaz seçildiğinde açılan ikincil/yüzer bir panelde gösterilmelidir; panel kapatılabilmelidir.
- Görünüm seçimi gerekiyorsa erişilebilir ve küçük bir kontrol olarak kalmalıdır. Topoloji varsayılan görünüm olmalıdır.
- Grafik yakınlaştırma, uzaklaştırma, sürükleme ve tüm topolojiyi görünüme sığdırma etkileşimlerini desteklemelidir.

### 13.3 Tam ekran modu

- Canlı İzleme ekranında açıkça erişilebilir bir tam ekran kontrolü bulunmalıdır.
- Tam ekrana geçildiğinde sol gezinme alanı, uygulamanın genel ağ araç çubuğu ve alt durum çubuğu gizlenmelidir.
- Topoloji grafiği ekranın kullanılabilir tamamını kaplamalıdır.
- İzlemeyi durdurma ve gerekli temel kontroller küçük bir yüzer araç çubuğu üzerinden erişilebilir kalmalıdır.
- `Esc` tuşu tam ekrandan çıkmalıdır; ayrıca görünür bir geri dönüş kontrolü bulunmalıdır.
- Tam ekrana girme veya çıkma canlı izleme oturumunu yeniden başlatmamalı, durdurmamalı ya da oturum durumunu değiştirmemelidir.
- Pencere yeniden boyutlandırıldığında veya tam ekran durumu değiştiğinde topoloji uygun şekilde yeniden ölçeklenmeli ve görünür kalmalıdır.

### 13.4 Canlı grafik davranışları

- Yeni keşfedilen cihazlar topolojiye yumuşak ve dikkat dağıtmayan bir animasyonla eklenmelidir.
- Cihaz erişilebilirlik durumu değiştiğinde düğüm ve bağlantı görsel durumu güncellenmelidir.
- Tek bir başarısız tarama cihazın çevrimdışı olduğunu kanıtlamamalıdır; mevcut kanıta dayalı durum/gecikme kuralları korunmalıdır.
- Bağlantı çizgileri yalnızca mantıksal izleme ilişkisini göstermeli; fiziksel bağlantı kanıtı gibi sunulmamalıdır.
- Animasyonlar performansı düşürmemeli ve azaltılmış hareket tercihine saygı göstermelidir.

### 13.5 Mimari ve değişiklik sınırları

- Mevcut `LiveMonitoringController`, `DeviceInventoryService` ve canlı tarama/veri toplama akışı korunmalıdır.
- Bu işin kapsamı öncelikle `NavigationRail`, `MainWindow` sayfa sunumu ve `WorkspacePage`/topoloji görünümünün kullanıcı arayüzü bileşimidir.
- Tam ekran davranışı sunum katmanında uygulanmalı; canlı izleme oturumunun yaşam döngüsüne bağlanmamalıdır.
- Mevcut ağ keşif algoritmaları, tarama motoru, cihaz envanteri semantiği ve geçmiş kayıt sistemi bu tasarım işi kapsamında yeniden yazılmamalıdır.
- Mevcut Ağ Haritası, cihaz detayları, geçmiş ve diğer sayfaların davranışları bozulmamalıdır.
- İlgisiz refactor, yeni özellik veya stabilite çalışması bu kapsama eklenmemelidir.

### 13.6 Uygulama sırası

1. Gezinme menüsündeki “Çalışma Alanı” etiketini “Canlı İzleme” olarak değiştir.
2. Canlı İzleme sayfasındaki büyük başlık/açıklama ve ayrı kontrol/durum kartlarını sadeleştir.
3. Topoloji grafiğini ana ve geniş çalışma alanı hâline getir.
4. Oturum ve ağ kontrollerini kompakt bir alana taşı.
5. Cihaz ayrıntılarını seçimle açılan ikincil/yüzer panele taşı.
6. Tam ekran giriş/çıkışını, `Esc` davranışını ve yüzer temel kontrolleri uygula.
7. Pencere boyutlandırma, yakınlaştırma, sürükleme ve görünüme sığdırma davranışlarını doğrula.
8. Canlı cihaz ekleme/durum güncelleme animasyonlarını ve azaltılmış hareket davranışını doğrula.
9. İlgili testleri çalıştır; yalnızca gerçekten çalıştırılan testlerin sonuçlarını kaydet.

### 13.7 Tamamlanma ölçütleri

- Menüde “Çalışma Alanı” yerine “Canlı İzleme” görünür.
- Canlı İzleme'ye girildiğinde kullanıcı doğrudan grafik merkezli ekrana ulaşır.
- Topoloji grafiği normal pencerede belirgin biçimde geniştir; gereksiz kartlar grafiği sıkıştırmaz.
- Tam ekran modunda uygulama kabuğu gizlenir ve grafik ekranı doldurur.
- `Esc` ve görünür kontrol ile tam ekrandan çıkılabilir.
- Tam ekran geçişleri sırasında canlı izleme oturumu kesintiye uğramaz.
- Cihaz seçimi ayrıntıları açar; seçim kaldırıldığında veya panel kapatıldığında grafik alanı yeniden genişler.
- Var olan keşif, cihaz durumu, geçmiş ve diğer sayfa davranışları korunur.
- Bu kapsam dışındaki dosyalara ve işlevlere dokunulmaz.

**Kapsam notu:** Bu bölüm yalnızca Canlı İzleme ekranının adlandırılması, sadeleştirilmesi ve tam ekran grafik deneyimini tanımlar. Tek başına kodun değiştirildiği veya özelliğin uygulandığı anlamına gelmez.

