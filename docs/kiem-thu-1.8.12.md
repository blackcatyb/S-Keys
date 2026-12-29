# S-Keys 1.8.12 · Tải tiếp và lịch sử cập nhật

[Tải S-Keys.exe](https://github.com/blackcatyb/S-Keys/releases/download/v1.8.12/S-Keys.exe) · [Ghi chú phát hành](releases/v1.8.12.md) · [Hướng dẫn chung](../README.md)

## Nâng cấp từ 1.8.11

Mở **Bảng điều khiển → Cài đặt khác → Menu → Hỗ trợ → Kiểm tra cập nhật**. Chờ xác minh thành công, chọn **Cài và mở lại** rồi xác nhận. Tệp chưa ký số. Chép đè tệp bằng tay sẽ không tạo bản sao tự động của 1.8.11.

Lần nâng cấp này sử dụng trình tải của 1.8.11. Sau khi mở lại, bạn có thể xem **Lịch sử cập nhật** ngay. Các nút điều khiển tải mới xuất hiện khi 1.8.12 tải một bản mới hơn.

## Khi mất mạng

![Minh họa gián đoạn trên desktop thử](ui-1.8.12/reconnect.png)

- Trong [Hỗ trợ](ui-1.8.12/page6.png), chọn [Tạm dừng](ui-1.8.12/paused.png) để giữ nguyên tiến trình rồi chọn **Tiếp tục** khi sẵn sàng. Tạm dừng thủ công có hiệu lực cho đến khi tiếp tục hoặc kết thúc phiên.
- Nếu kết nối bị gián đoạn trong khi tải, S-Keys tự thử lại sau 5, 15, 30, 60 rồi tối đa 120 giây mỗi lần. Khi lấy thông tin phiên bản ban đầu, S-Keys thử lại tối đa ba lần. Trong **Thay đổi và khôi phục**, chọn **Thử lại ngay** khi mạng trở lại hoặc **Hủy tải** để bỏ phần tải dở.
- Khi có quyền ghi, phần đã nhận được lưu tại `Updates\download.part` trong thư mục dữ liệu. Nếu đã thoát S-Keys, chọn **Kiểm tra cập nhật** sau khi mở lại. Chỉ dữ liệu đúng phiên bản, dung lượng và SHA-256 mới được dùng lại. Nếu không lưu được tệp tạm, S-Keys giữ phần tải dở trong bộ nhớ của phiên đang chạy.
- Nếu máy chủ trả về toàn bộ tệp hoặc trả sai khoảng byte, S-Keys có thể tải từ đầu. Lỗi xác minh và giới hạn truy cập không được coi là mất mạng. Nút [Cài và mở lại](ui-1.8.12/ready-update.png) chỉ hiện sau khi tệp đầy đủ đã được xác minh.

## Lịch sử trong Hỗ trợ

![Trang lịch sử với dữ liệu minh họa](ui-1.8.12/history.png)

**Trên máy này** hiển thị tối đa 50 sự kiện gần nhất, mới nhất ở trên, theo giờ địa phương. Từ 1.8.12, S-Keys lưu các lần tải thành công, hẹn lại, bỏ qua, nâng cấp và yêu cầu khôi phục trong `Updates\history.txt` tại thư mục dữ liệu đã chọn. Lịch sử không chứa nội dung gõ. Bản cũ không ghi lại kết quả khôi phục nên mục yêu cầu chỉ cho biết bạn đã đồng ý quay lại. Không suy đoán lịch sử cài đặt trước đây.

**Nội dung từng phiên bản** cho phép chọn một trong 13 phiên bản từ 1.8.0 đến 1.8.12, đọc ngoại tuyến từ EXE. Có [giao diện tối](ui-1.8.12/page24.png). Các ảnh dùng dữ liệu thử.

## Kiểm thử ngày 29/12/2026

- Trên desktop ẩn, đạt 112 kiểm tra cập nhật, 487 kiểm tra giao diện, 133.505 kiểm tra lõi, 97 kiểm tra clipboard và 10.000 lượt Telex/VNI. Đã kiểm tra hai kiến trúc TSF và đối chiếu 16 tài nguyên trong EXE.
- [Bài thử tải tiếp](../Source/tests/transfer.cpp) dùng chính mã tải mới với tệp công khai của GitHub. Tạm dừng ở 256 KiB, tiếp tục rồi mô phỏng lỗi kết nối của riêng yêu cầu tải ở 1 MiB. Kiểm tra hai phản hồi HTTP 206, mã SHA-256 và việc dọn tệp tạm. Kết nối mạng của máy giữ nguyên.
- [Bài thử nâng cấp](../Source/tests/upgrade.cpp) chạy trên máy ảo Windows tạm của GitHub sau khi phát hành. Bài thử mở hai bản EXE chính thức trên desktop riêng, kiểm tra từ chối trước khi đồng ý, xác nhận lịch sử, thử bản sao bị sửa, khôi phục và kiểm tra dữ liệu mẫu. Xem kết quả tại công việc **upgrade-and-restore** trong [GitHub Actions](https://github.com/blackcatyb/S-Keys/actions/workflows/windows.yml).

**Đề xuất tiếp theo** là kiểm tra dung lượng trống trước khi tải và cho phép xuất lịch sử ra tệp CSV.
