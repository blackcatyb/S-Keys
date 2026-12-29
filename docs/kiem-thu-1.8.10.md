# S-Keys 1.8.10 · Cập nhật từ GitHub

[Tải S-Keys.exe](https://github.com/blackcatyb/S-Keys/releases/download/v1.8.10/S-Keys.exe) · [Ghi chú phát hành](releases/v1.8.10.md) · [Hướng dẫn chung](../README.md)

## Cách sử dụng

Mở **Bảng điều khiển → Cài đặt khác → Menu → Hỗ trợ**. Nút **Kiểm tra cập nhật** vẫn dùng được khi đã bỏ chọn kiểm tra tự động. Có thể xem [giao diện tối](ui-1.8.10/support-16.png).

![Hỗ trợ và kiểm tra cập nhật](ui-1.8.10/support-6.png)

- **Tự động** được bật mặc định. Khi có khoảng nghỉ sau lúc mở ứng dụng, S-Keys kiểm tra bản ổn định mới nhất của [blackcatyb/S-Keys](https://github.com/blackcatyb/S-Keys/releases). Lần kiểm tra thành công được ghi theo giờ UTC để tránh gọi lại mỗi lần mở. Nếu bị gián đoạn, chương trình vẫn gõ được và thử lại sau khoảng một giờ trong phiên hiện tại.
- **Dữ liệu** chỉ gồm yêu cầu tải metadata và tệp phát hành qua HTTPS. S-Keys không gửi văn bản, tên ứng dụng đang gõ, từ điển cá nhân hoặc cấu hình. Hai trường `checkUpdates` và `lastUpdateCheck` nằm trong `S-Keys.ini` tại thư mục đã chọn. Tắt tùy chọn này để ngừng kiểm tra nền.
- **Cài đặt** chỉ thực hiện sau khi bấm **Cài và mở lại** và đồng ý trong hộp xác nhận. Tệp tạm được tạo cạnh EXE để có thể đổi tên trong cùng thư mục. Nếu chưa cài, tệp được dọn khi thoát bình thường. Hãy giữ S-Keys trong thư mục bạn có quyền ghi. Bộ gõ không tự yêu cầu nâng quyền hoặc đăng ký lại TSF.
- **Khôi phục** dùng bản cũ giữ tạm cạnh EXE. Ứng dụng chờ tiến trình mới đọc cấu hình, từ điển và tạo cửa sổ trước khi bàn giao. Nếu bản mới thoát sớm, chương trình thử khôi phục bản cũ. Khi Windows khóa tệp và ngăn khôi phục, thông báo sẽ chỉ vị trí bản sao. Cơ chế này không bảo đảm khôi phục khi mất điện giữa hai lần đổi tên.

## Kiểm thử ngày 29/12/2026

| Hạng mục | Kết quả trên máy phát triển |
| --- | --- |
| So sánh phiên bản, từ chối bản thử, dữ liệu lỗi, SHA-256, giới hạn tải, tên miền, tùy chọn và chính sách chữ ký | 64 kiểm tra đạt |
| Thay tệp trên hai tiến trình thử biệt lập | Mở được bản mới và dọn bản sao. Khi mô phỏng khởi động lỗi, EXE cũ được khôi phục đúng từng byte |
| Truy cập GitHub từ trình thử | Đọc v1.8.9, tải đúng 7.948.800 byte, khớp SHA-256 và thông tin sản phẩm. Không chạy tệp tải về |
| Giao diện, gồm Hỗ trợ ở chế độ sáng và tối | 460 kiểm tra đạt |
| Lõi nhập liệu và clipboard biệt lập | 133.505 và 97 kiểm tra đạt |
| 5.000 cặp tự sửa với Telex và VNI, Space rồi Backspace | 10.000 lượt đạt |
| Tài nguyên nhúng, TSF x86 và x64 | 13/13 tài nguyên khớp. Hai bản TSF đạt thử nghiệm riêng |
| Ký số khi thiếu chứng thư | Dừng với thông báo lỗi. Chưa thử ký bằng chứng thư thật |

## Dành cho người phát hành

Chạy `Build.bat -UItest -Changes "Mô tả thay đổi"` để tạo phiên bản mới. Dùng `Build.bat -UItest` để kiểm tra lại cùng phiên bản. [Các bài kiểm tra](../Source/tests/Update.ps1) dùng tệp riêng trong `tmp/build/restart-test`. Có thể kiểm tra tải từ GitHub bằng `tmp\build\old-test.exe --github` sau khi build.

[GitHub Actions](../.github/workflows/windows.yml) biên dịch và kiểm thử trên Windows khi có thay đổi ở nhánh chính hoặc yêu cầu hợp nhất. Để duyệt một bản phát hành mới, tạo tệp `docs/releases/vX.Y.Z.md` cùng phiên bản với EXE. Cuối tệp cần một dòng gồm `SHA-256`, một dấu cách và 64 ký tự hex của tệp đã kiểm tra. Chỉ luồng trên nhánh `main` của kho chính có thể tạo bản phát hành khi kết quả trùng khớp. Không thay thế bản đã công bố. Nếu mã khác nhau, cần đối chiếu lại tệp trước khi phát hành.

### Ký số tùy chọn

Bản 1.8.10 phát hành chưa ký. Khi có chứng thư ký mã trong `Cert:\CurrentUser\My` và Windows SDK, đặt biến môi trường `SKEYS_SIGN_THUMBPRINT` bằng dấu vân tay của chứng thư và `SKEYS_TIMESTAMP_URL` bằng URL HTTPS của dịch vụ đóng dấu thời gian. [Bước ký](../Source/Sign.ps1) dùng SignTool với SHA-256, kiểm tra chữ ký và dấu thời gian trước khi xuất EXE. Không đưa khóa riêng, mật khẩu hoặc PFX lên GitHub. Máy chạy GitHub Actions mặc định không có chứng thư này. Bản ký cục bộ cần phát hành riêng nếu mã SHA-256 khác với bản biên dịch trên máy chủ.

SHA-256 được lấy từ cùng nguồn phát hành trên GitHub. Người dùng cần tin cậy nguồn này với bản chưa ký. Nếu EXE hiện tại đã được ký hợp lệ, trình cập nhật yêu cầu bản mới giữ cùng chứng thư. Đổi chứng thư cần kiểm tra và cài thủ công. Chưa có phiên bản chính thức sau 1.8.10 để thử nâng cấp trên máy người dùng.

**Đề xuất tiếp theo** là cho phép hoãn nhắc cập nhật, hiển thị các thay đổi ngay trong Hỗ trợ và hỗ trợ chuyển đổi chứng thư có xác nhận.
