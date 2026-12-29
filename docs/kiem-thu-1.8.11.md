# S-Keys 1.8.11 · Thay đổi và khôi phục

[Tải S-Keys.exe](https://github.com/blackcatyb/S-Keys/releases/download/v1.8.11/S-Keys.exe) · [Ghi chú phát hành](releases/v1.8.11.md) · [Hướng dẫn chung](../README.md)

## Từ 1.8.10 lên 1.8.11

Để giữ bản sao của 1.8.10, hãy cập nhật **từ ứng dụng đang dùng**. Mở **Bảng điều khiển → Cài đặt khác → Menu → Hỗ trợ → Kiểm tra cập nhật**. Đợi S-Keys tải xong rồi chọn **Cài và mở lại**. Đối chiếu phiên bản, mã SHA-256 và xác nhận. Khi từ chối, bộ gõ vẫn dùng bản cũ. Bản phát hành này chưa ký số.

Ở lần nâng cấp này, ứng dụng 1.8.10 vẫn hiển thị giao diện cũ trong khi tải. Sau khi khởi động lại, mở [Hỗ trợ](ui-1.8.11/page6.png) → **Thay đổi và khôi phục** để xem ghi chú đã nhúng trong 1.8.11. Nút kiểm tra thủ công cũng mở trang này.

## Theo dõi và hẹn nhắc

![Minh họa thanh tiến trình bằng dữ liệu thử](ui-1.8.11/progress-update.png)

Ảnh trên minh họa trạng thái 63% bằng dữ liệu thử. Khi tải thật, số MB và thanh tiến trình dựa trên số byte thực nhận. Đạt 100% nghĩa là đã nhận đủ dữ liệu. **Cài và mở lại** chỉ hiện sau khi kiểm tra tệp. Nếu tải rất nhanh, thanh có thể chuyển thẳng sang trạng thái đã tải xong.

- **Nhắc lại sau 24 giờ** hoãn đúng phiên bản đã chọn. Để nhận nhắc tự động, bật tùy chọn kiểm tra hằng ngày và mở S-Keys khi có mạng.
- **Bỏ qua bản này** ngăn tải và thông báo tự động cho phiên bản đó. Bản mới hơn vẫn được xét. Dùng **Kiểm tra cập nhật** để tải lại ngay.
- Các lựa chọn nằm trong `S-Keys.ini` ở thư mục dữ liệu hiện tại. Thời điểm nhắc tính theo phút UTC. Không gửi nội dung gõ lên GitHub. Ghi chú GitHub là văn bản chỉ đọc. Khi ngoại tuyến vẫn xem được ghi chú của bản đã cài.

## Khôi phục

Sau khi nâng cấp thành công từ EXE chính thức, S-Keys lưu một bản sao trong `Updates\previous.bin` thuộc thư mục dữ liệu (mặc định `D:\AppData\S-Keys`). Cần quyền ghi ở cả thư mục dữ liệu và thư mục EXE. Chừa thêm khoảng 8 MB cho bản sao của 1.8.10.

Chọn **Khôi phục v1.8.10**, đợi kiểm tra bản sao, chọn **Xác nhận khôi phục** rồi đồng ý trong hộp thoại. Thao tác này dùng tệp cục bộ, giữ thư mục dữ liệu và từ điển cá nhân. Bản cũ có thể không hiểu các tùy chọn mới. Nếu muốn giữ bản cũ lâu dài, tắt kiểm tra tự động sau khi quay lại.

Ứng dụng chỉ nhận bản sao có phiên bản thấp hơn và mã SHA-256 trùng với bản phát hành đã duyệt khi biên dịch. Cài mới, chép đè EXE thủ công hoặc đổi sang thư mục dữ liệu không có bản sao sẽ không hiện nút khôi phục. Khi gián đoạn giữa các lần đổi tên hoặc gặp khóa tệp của Windows, có thể cần khôi phục thủ công.

## Kiểm thử và cách ly

Ngày 29/12/2026, bản thử trên desktop riêng đạt 77 kiểm tra cập nhật, 469 kiểm tra giao diện, 133.505 kiểm tra lõi, 97 kiểm tra clipboard và 10.000 lượt Telex/VNI. Đối chiếu 15/15 tài nguyên, kiểm tra TSF x86/x64 và tình huống khởi động lỗi đều đạt.

[Trình chạy](../Source/tests/isolated.cpp) tạo một desktop mới, kiểm tra `UOI_IO=0` trước khi chạy. Không chuyển desktop. Kiểm tra clipboard tạo thêm window station không tương tác. Phần thử giao diện dùng điều khiển của ứng dụng với dữ liệu mẫu. [Bài thử hai bản chính thức](../Source/tests/upgrade.cpp) chỉ được chạy trong máy ảo Windows tạm của GitHub Actions, dùng cấu hình mới và kiểm tra từng tiến trình thuộc desktop riêng. Xem trạng thái công việc **upgrade-and-restore** trong [GitHub Actions](https://github.com/blackcatyb/S-Keys/actions/workflows/windows.yml) để phân biệt kết quả sau phát hành với kiểm thử trước phát hành.

**Đề xuất tiếp theo** là kiểm tra dung lượng khả dụng trước khi tải và thêm tùy chọn xuất bản sao dự phòng sang thư mục do người dùng chọn.
