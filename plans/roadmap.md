# LeoRadar — Yol Haritası

> **Amaç:** LeoRadar'ın uzun vadeli yönünü, geliştirme sırasını ve temel önceliklerini tek bakışta anlaşılır biçimde tanımlamak. Bu belge günlük görev takip listesi değildir.

## 1. Projenin yönü

LeoRadar; yerel ağları keşfetmek, cihazları doğru ve anlaşılır biçimde tanımlamak, canlı ağ durumunu görselleştirmek ve ihtiyaç duyulduğunda daha derin teknik analiz sunmak için geliştirilen açık kaynaklı bir masaüstü uygulamasıdır.

Teknoloji temeli C++20, Qt 6 Widgets ve CMake'tir. Linux öncelikli geliştirme platformudur; Windows ve macOS da projenin uzun vadeli destek hedefleri arasındadır. **Bu çalışma akışında bizim geliştirme ve doğrulama odağımız Arch Linux'tur.** Organizasyondaki diğer geliştiriciler Windows ve macOS tarafındaki çalışmaları sürdürebilir.

Ürünün kapsamı, kullanıcı akışları ve özellik davranışları [product-spec.md](product-spec.md) belgesinde; canlı izleme tasarım hedefleri ise [livemonitor.md](livemonitor.md) belgesinde tanımlanır. Uygulamanın mevcut mimarisi [architecture.md](../docs/architecture.md) içinde belgelenir.

## 2. Geliştirme ilkeleri

- **Önce doğruluk ve güvenilirlik:** Yeni özelliklerden önce mevcut tarama, cihaz kimliği, ağ kapsamı ve canlı veri davranışı güvenilir olmalıdır.
- **Mevcut işlevleri koru:** Refactor veya mimari iyileştirme, çalışan kullanıcı davranışını gerekçesiz bozmamalıdır.
- **Kanıta dayalı geliştirme:** Ağ durumu ve cihaz ilişkileri tahminleri kesin gerçek gibi sunulmamalıdır.
- **Kademeli mimari:** Büyük yeniden yazımlar yerine küçük, test edilebilir ve geri alınabilir iyileştirmeler tercih edilmelidir.
- **Ölçerek iyileştir:** Performans ve ölçek sorunları ölçümle belirlenmeli; kanıtsız optimizasyon veya soyutlama yapılmamalıdır.
- **Gizlilik ve kapsam:** Tarama hedefi, yöntemleri ve olası etkisi kullanıcı tarafından anlaşılmalı; veri varsayılan olarak yerel kalmalıdır.
- **Gerçek tamamlanma:** Bir yetenek yalnızca kodda bulunmasıyla değil, uygun test ve hedef platformlarda doğrulamayla güvenilir kabul edilir.

## 3. Geliştirme sırası

Geliştirme sırası aşağıdaki stratejik aşamalara dayanır. Bunlar tek tek işaretlenecek görevler değil, işlerin hangi sırayla ele alınacağını belirleyen kalıcı önceliklerdir.

### Aşama 1 — Mevcut durumun doğrulanması

Mevcut kod ve açık sorunlar incelenerek gerçek hatalar, teknik borç, tekrar eden kayıtlar ve kanıt bekleyen iddialar ayrıştırılır. Sorunların etkisi, tekrar üretilebilirliği, platform kapsamı ve birbirine bağımlılığı anlaşılır hâle getirilir.

### Aşama 2 — Ağ kapsamı ve cihaz kimliği doğruluğu

Seçilen arayüz, gerçek çıkış rotası, özel CIDR, VPN/çoklu adaptör koşulları ve ağ değişiklikleri doğru ele alınmalıdır. MAC ve IP gözlemleri kaynak/zaman bağlamıyla değerlendirilmelidir; DHCP değişimleri veya IP'nin yeniden kullanılması yanlış cihaz kimliği üretmemelidir.

### Aşama 3 — Canlı veri ve envanter tutarlılığı

Canlı izleme, cihaz envanteri ve keşif sonuçları aynı güvenilir veri modeline dayanmalıdır. Güncel erişilebilirlik kanıtı, geçmiş metadata ve işletim sistemi komşu önbelleği birbirinden ayrılmalıdır. Kısmi veya iptal edilmiş tarama yanlış çevrimdışı sonucu oluşturmamalıdır.

### Aşama 4 — Geçmiş ve kalıcı veri güvenilirliği

Yerel geçmiş, karşılaştırma ve dışa aktarma işlemleri eşzamanlılık, bozuk veri, yazma hatası, şema değişikliği ve büyük envanter koşullarında güvenilir çalışmalıdır. Geçmiş, canlı envanterin yerine geçmemelidir.

### Aşama 5 — Performans ve arayüz sağlamlığı

Küçük, orta ve büyük ağlarda tarama, tablo, filtreleme, harita ve dışa aktarma davranışları ölçülmelidir. Arayüz güncellemeleri artımlı olmalı, ana iş parçacığını bloke etmemeli ve eski veriyi güncelmiş gibi göstermemelidir.

### Aşama 6 — CI, platform ve yayın güvenilirliği

Desteklenen platformlarda derleme, test, temiz kurulum, temel tarama, iptal, yükseltme ve kaldırma davranışları doğrulanmalıdır. Bizim çalışma akışımızda Arch Linux (CachyOS dahil) derleme, test ve gerçek kullanım doğrulaması önceliklidir; Windows ve macOS doğrulaması ilgili platform üzerinde çalışan geliştiricilerin sorumluluğundadır. Yayın süreci aynı kaynak commit'ini ve doğrulanmış artifact'ları temel almalıdır.

### Aşama 7 — Ürün kapsamının genişletilmesi

Stabilite temeli güvenceye alındıktan sonra ürün gereksinimlerinde tanımlanan daha ileri özellikler önceliklendirilir. Bunlar arasında daha kapsamlı TCP/UDP ve servis analizi, ek görselleştirmeler, IPv6 ve gelişmiş ağ bilgileri bulunabilir. Her yeni özellik açık kullanıcı kapsamı, kaynak sınırları, gizlilik ve platform davranışıyla tasarlanmalıdır.

## 4. Stabilite kapısının anlamı

Yeni büyük özellik geliştirmeye geçmeden önce kritik ve yüksek etkili doğrulanmış sorunlar çözülmüş veya gerekçeli biçimde ertelenmiş olmalıdır. Ağ kapsamı, cihaz kimliği, canlı veri, geçmiş, performans ve yayın akışı için uygun test ve hedef platform doğrulamaları bulunmalıdır. Bizim doğrudan sorumluluğumuzdaki değişiklikler Arch Linux üzerinde doğrulanmalıdır.

Stabilite, yalnızca CI'nin yeşil olması değildir: gerçek ağlarda yanıltıcı sonuç üretmemek, hataları güvenli yönetmek, mevcut işlevleri korumak ve kullanıcıya dürüst durum bilgisi sunmak da bu kapının parçasıdır.

## 5. Diğer proje belgeleri

Belgeler farklı amaçlara hizmet eder; aynı görev listesi birden fazla yerde tutulmaz.

| Belge | Sorumluluğu |
|---|---|
| [product-spec.md](product-spec.md) | Ürün vizyonu, kullanıcı deneyimi ve özellik gereksinimleri |
| [livemonitor.md](livemonitor.md) | Canlı izleme ve ağ topolojisi tasarım hedefleri |
| [architecture.md](../docs/architecture.md) | Mevcut yazılım mimarisi, veri akışı ve katman sınırları |
| [design-system.md](../docs/design-system.md) | Görsel dil, tema, QSS ve UI bileşen ilkeleri |
| [testing.md](../docs/testing.md) | Test yaklaşımı, kalite güvencesi ve doğrulama yöntemi |
| [release-checklist.md](../docs/release-checklist.md) | Yayın öncesi somut doğrulama ve yayın kapıları |

## 6. Dokümantasyon ilkesi

Bu yol haritası stratejik yönü ve geliştirme sırasını korur; günlük commit'leri, tamamlanan küçük işleri veya sürekli değişen test durumlarını takip etmez. Ürün hedefleri değişirse ilgili gereksinim belgesi güncellenir. Mimari ve tasarım kararları kendi belgelerinde tutulur. Yayın checklist'i yalnızca gerçek yayın hazırlığı sırasında güncellenir.

Yeni kararlar mevcut bir ilkeyle çelişiyorsa çelişki ve gerekçesi ilgili belgede açıkça açıklanır. Sohbet geçmişi tek kayıt kaynağı değildir; geliştirmeye devam ederken ilgili proje belgeleri esas alınır.
