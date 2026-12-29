<p align="center"><img src="Source/Icon/S-Keys.png" alt="Logo S-Keys" width="84"></p>
<h1 align="center">S-Keys · Bộ gõ tiếng Việt cho Windows</h1>
<p align="center">Gõ Telex hoặc VNI, tự sửa chính tả và chuyển linh hoạt giữa tiếng Việt và tiếng Anh ngay trong câu.</p>
<p align="center">
  <a href="https://github.com/blackcatyb/S-Keys/releases/latest/download/S-Keys.exe"><b>Tải S-Keys.exe</b></a> ·
  <a href="https://github.com/blackcatyb/S-Keys/releases">Các phiên bản</a> ·
  <a href="docs/kiem-thu-1.8.12.md">Kết quả kiểm thử</a> ·
  <a href="https://github.com/blackcatyb/S-Keys/issues">Báo lỗi</a>
</p>
<p align="center">Phiên bản <!-- current -->1.8.12 · Windows 10/11 x64 · Bản miễn phí · Hoạt động ngoại tuyến</p>

## Cập nhật từ GitHub

**Đang dùng 1.8.10 hoặc 1.8.11?** Chọn **Hỗ trợ → Kiểm tra cập nhật → Cài và mở lại** để giữ bản sao trước khi nâng cấp. Chép đè EXE thủ công sẽ không tạo bản sao này.

Từ **1.8.12**, S-Keys giữ lại phần tải dở và tự thử lại khi mất mạng. Trong **Hỗ trợ**, bạn có thể tạm dừng, tiếp tục hoặc xem [lịch sử cập nhật](docs/ui-1.8.12/history.png) ngoại tuyến. Các nút tải mới xuất hiện từ lần tải bằng 1.8.12. [Hướng dẫn và giới hạn](docs/kiem-thu-1.8.12.md).

Từ **1.8.11**, trong **Hỗ trợ → Thay đổi và khôi phục**, bạn có thể đọc ghi chú phiên bản, theo dõi số MB và phần trăm tải, hẹn nhắc sau 24 giờ, bỏ qua một phiên bản hoặc khôi phục bản sao đã xác minh. [Xem hướng dẫn và giới hạn](docs/kiem-thu-1.8.11.md).

<p align="center"><img src="docs/ui-1.8.12/reconnect.png" width="650" alt="Minh họa trạng thái tự kết nối lại với dữ liệu thử"></p>

**Đang dùng 1.8.9 hoặc cũ hơn?** Hãy [tải EXE mới](https://github.com/blackcatyb/S-Keys/releases/latest/download/S-Keys.exe), thoát S-Keys và thay tệp cũ một lần. Từ bản **1.8.10**, mở **Bảng điều khiển → Cài đặt khác → Menu → [Hỗ trợ](docs/ui-1.8.10/support-6.png)** rồi chọn **Kiểm tra cập nhật**.

S-Keys tự kiểm tra và tải bản ổn định mới mỗi ngày khi có kết nối. Sau khi xác minh tệp, chọn **Cài và mở lại** rồi xác nhận. Bạn có thể tắt kiểm tra tự động để gõ hoàn toàn ngoại tuyến. [Xem chi tiết về xác minh, phục hồi và ký số](docs/kiem-thu-1.8.10.md).

Khi [thử cập nhật và khôi phục](https://github.com/blackcatyb/S-Keys/actions/workflows/windows.yml), máy ảo tạm dùng một desktop ẩn và chỉ thao tác trên cửa sổ khớp với cả tệp EXE và nhóm tiến trình thử.

## Bắt đầu trong một phút

1. Tải [S-Keys.exe](https://github.com/blackcatyb/S-Keys/releases/latest/download/S-Keys.exe) và lưu ở thư mục bạn muốn dùng lâu dài. Từ điển đã nằm trong EXE. Nếu đang dùng bản cũ, nhấp phải biểu tượng **V/E** và chọn **Thoát S-Keys** trước khi thay tệp.
2. Mở S-Keys bằng quyền người dùng thông thường. Chọn **Tiếng Việt** và **Telex** hoặc **VNI**. Tạm tắt bộ gõ tiếng Việt khác để tránh xử lý phím hai lần.
3. Mở ô soạn thảo. Với Telex, gõ `tooi caanf guwri file cho banj` để nhận **tôi cần gửi file cho bạn**.

<p align="center"><img src="docs/ui-1.8.9/panel.png" alt="Bảng điều khiển S-Keys với tùy chọn kiểu gõ, phím chuyển và tự sửa" width="480"></p>

| Thao tác | Cách dùng |
| --- | --- |
| Đổi Việt / Anh | Nhấp trái biểu tượng **V/E** trên khay hệ thống, hoặc dùng **Ctrl + Shift** hay **Alt + Z** theo cấu hình. |
| Mở cài đặt | Nhấp phải biểu tượng **V/E** rồi chọn **Bảng điều khiển**. |
| Đổi cách hiểu một từ | Nhấn **Shift + Esc** trước dấu cách trong Telex hoặc Telex giản lược. Bật ghi nhớ để dùng lại lựa chọn ở lần sau. |
| Tự sửa chính tả | Bật **Tự sửa khi nhấn Space**. Nhấn **Esc** trước dấu cách nếu muốn giữ nguyên. |
| Hoàn tác tự sửa | Nhấn **Backspace** ngay sau khi từ vừa được sửa. |

## Một chuỗi phím, hai cách đọc

Khi bật nhận diện theo câu trong chế độ **V**, S-Keys xét các từ vừa gõ để quyết định nên ghép dấu hay giữ nguyên từ tiếng Anh. Các ví dụ dưới đây dùng Telex và chưa đặt lựa chọn riêng cho từng từ.

| Gõ | Kết quả |
| --- | --- |
| `please send me a car now` | please send me a car now |
| `thawts now` | thắt nơ |
| `banhs test` | bánh tét |
| `w` · `ww` · `web` | ư · w · web |
| `wngs dungj` | ứng dụng |
| `boor xung` rồi nhấn **Space** | bổ sung |

Trong **Cài đặt khác → Gợi ý → [Từ điển Anh – Việt](docs/ui-1.8.9/page12.png)**, bạn có thể xem, sửa, ghim hoặc xóa từng lựa chọn. Từ đã ghim được ưu tiên hơn ngữ cảnh. S-Keys lưu tối đa 2.000 lựa chọn cá nhân.

## Tính năng

- **Gõ và sửa lỗi ngoại tuyến.** Từ điển tiếng Anh có 116.422 mục. Bộ [5.000 cặp tự sửa](docs/tu-sua-5000.md) xử lý lỗi khi kết thúc từ. Có thể bật học lỗi thường gặp và gợi ý từ tiếp theo riêng biệt.
- **Tương thích với văn bản cũ.** Hỗ trợ Unicode, TCVN3 và VNI Windows. Có tùy chọn nhận diện phông chữ và dùng clipboard cho Unicode trong trình soạn thảo cần cách nhập này, chẳng hạn MicroStation V8i.
- **Thiết lập theo ứng dụng.** Ghi nhớ cách nhập phù hợp với từng ứng dụng, quản lý gõ tắt và tùy chọn khởi động cùng Windows.

## Dữ liệu và giới hạn

Cấu hình mặc định nằm trong `D:\AppData\S-Keys`. Bạn có thể đổi thư mục trong **Cài đặt khác**. S-Keys xử lý ngữ cảnh tại máy. Phần nhận diện câu chỉ giữ ngữ cảnh tạm trong bộ nhớ. Từ bạn chọn ghi nhớ được lưu trong `S-Keys.ini`. Tránh gửi tệp cấu hình hoặc văn bản riêng tư khi [báo lỗi](https://github.com/blackcatyb/S-Keys/issues).

Bộ gõ bỏ qua ô mật khẩu và mã xác thực khi nhận diện được. Ô tự vẽ, ứng dụng chạy ở quyền cao hơn và từ chuyên ngành có thể cần xử lý riêng. Nếu gặp lỗi, hãy ghi phiên bản Windows, ứng dụng, kiểu gõ, chuỗi phím mẫu, kết quả nhận được và kết quả mong muốn.

**Cấu hình đề xuất** gồm Windows 10/11 x64, CPU 2 nhân, RAM 4 GB và 30 MB trống cho ứng dụng. Bản [1.8.12](https://github.com/blackcatyb/S-Keys/releases/tag/v1.8.12) chưa ký số. Có thể kiểm tra tệp đã tải bằng PowerShell trong thư mục chứa EXE.

```powershell
Get-FileHash .\S-Keys.exe -Algorithm SHA256
```

SHA-256 của **S-Keys.exe 1.8.12** (8.081.920 byte) là `43EAA779A87EB1FDC79B1C9B0B3D798C2E5E92CF05BC8A94D1AFFF02D42149CF`.

## Biên dịch từ mã nguồn

Tải [mã nguồn 1.8.12](https://github.com/blackcatyb/S-Keys/archive/refs/tags/v1.8.12.zip), giải nén và mở PowerShell tại thư mục có `Build.bat`.

```powershell
.\Build.bat -UItest
```

Lần biên dịch đầu cần Internet để tải LLVM-MinGW nếu máy chưa có bộ công cụ trong `tmp`. [Kịch bản biên dịch](Source/Build.ps1) kiểm tra SHA-256 của gói tải về, tạo biểu tượng từ [logo](Source/Icon/), biên dịch các thành phần và đóng gói vào `Release\S-Keys.exe`. Thành phần TSF x86 và x64 đang thử nghiệm. Biên dịch và kiểm thử không đăng ký TSF vào Windows.

- [Source](Source/) chứa mã C++17, giao diện Windows, xử lý phím và [các bài kiểm thử](Source/tests/).
- [Include](Include/) chứa từ điển và thông báo bản quyền. Xem [nguồn dữ liệu](Include/NOTICE.txt), [CMUdict](Include/CMUdict-LICENSE.txt) và [LLVM](Include/LLVM-LICENSE.txt).
- [Báo cáo 1.8.9](docs/kiem-thu-1.8.9.md) ghi nhận 133.505 kiểm tra lõi, 452 kiểm tra giao diện, 97 kiểm tra clipboard và 10.000 lượt tự sửa, hoàn tác bằng Telex và VNI đều đạt. Thử nghiệm Word, Excel và Chrome dùng phím mô phỏng trong cửa sổ thật với dữ liệu thử riêng.

## Lịch sử cập nhật

<!-- updates -->

### 1.8.12 · 29/12/2026

- Tạm dừng và tiếp tục tải, tự thử lại khi mất kết nối, xem lịch sử cập nhật trên máy và nội dung từng phiên bản trong Hỗ trợ.
- Đạt 112 kiểm tra cập nhật và 487 kiểm tra giao diện trên desktop ẩn. Lượt tải thử từ GitHub nối lại thành công hai lần, khớp SHA-256. [Báo cáo và giới hạn](docs/kiem-thu-1.8.12.md) · [Ghi chú phát hành](docs/releases/v1.8.12.md)

### 1.8.11 · 29/12/2026

- Hiển thị ghi chú và tiến trình tải, hẹn nhắc sau 24 giờ, bỏ qua từng phiên bản và khôi phục từ bản sao đã xác minh.
- Đạt 77 kiểm tra cập nhật và 469 kiểm tra giao diện trên desktop riêng. [Kiểm thử và giới hạn](docs/kiem-thu-1.8.11.md) · [Ghi chú phát hành](docs/releases/v1.8.11.md)

### 1.8.10 · 29/12/2026

- Thêm kiểm tra và tải bản cập nhật từ GitHub trong Hỗ trợ, xác nhận trước khi cài, khôi phục khi bản mới không mở được và tự động kiểm thử phát hành.
- Đạt 64 kiểm tra cập nhật, 460 kiểm tra giao diện và hai tình huống khởi động lại thành công hoặc phải khôi phục. [Kết quả và giới hạn](docs/kiem-thu-1.8.10.md) · [Ghi chú phát hành](docs/releases/v1.8.10.md)

### 1.8.9 · 28/12/2026

- Nhận diện Anh – Việt theo ngữ cảnh câu, ghi nhớ cách gõ từng từ bằng Shift + Esc và thêm trang quản lý từ điển Anh – Việt cá nhân.

**Đề xuất tiếp theo** là kiểm tra dung lượng trước khi tải và cho phép xuất lịch sử cập nhật.

## Hỗ trợ

**Vũ Hà Sơn** · [vuhason91@gmail.com](mailto:vuhason91@gmail.com) · [GitHub Issues](https://github.com/blackcatyb/S-Keys/issues)

S-Keys là **bản miễn phí**. Tác giả chưa công bố giấy phép riêng cho mã nguồn S-Keys. Các thành phần và dữ liệu bên thứ ba giữ điều kiện sử dụng tương ứng.
