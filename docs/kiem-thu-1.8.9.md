# S-Keys 1.8.9 · Kiểm tra gõ xen tiếng Anh và tiếng Việt

Ngày 28/12/2026 · [EXE phát hành](https://github.com/blackcatyb/S-Keys/releases/download/v1.8.9/S-Keys.exe) · [README](../README.md)

## Kết quả trong ứng dụng

Đã dùng [trình thử phím](../Source/tests/live.cpp) với mã xử lý bàn phím của bản phát hành. Phím mô phỏng có dấu nhận diện riêng, chỉ được xử lý trong cửa sổ thử có tiêu điểm. [Quy trình thử](../Source/tests/hosts.ps1) tạo một tài liệu Word trống, một sổ Excel trống và một biểu mẫu cục bộ trong hồ sơ Chrome riêng. Không gửi nội dung lên trang web hay chỉnh tài liệu đang làm việc.

| Ứng dụng | Câu song ngữ và tự sửa | Đổi cách gõ, lưu, nạp lại và đổi ngược | Kiểm tra riêng |
| --- | --- | --- | --- |
| Word | Đạt | Đạt | Đọc lại tài liệu, Word tự viết hoa chữ đầu tiên |
| Excel | Đạt | Đạt | A1 đúng, B1 giữ công thức `=SUM(1,2)`, C1 giữ chuỗi `12/3` |
| Chrome | Đạt | Đạt | Đọc lại ô nhiều dòng trên biểu mẫu ngoại tuyến |

Ba ứng dụng nhận cùng một chuỗi phím, bắt đầu với **V, Telex**. Phần kết quả sau đây lấy từ ô A1 và Chrome. Trong Word, chữ đầu là **Tôi**.

> tôi cần gửi file cho bạn please send me a car now thắt nơ bánh tét ứng dụng bổ sung nơ nơ now now web wweb

1. Nhập `tooi caanf guwri file cho banj please send me a car now thawts now banhs test wngs dungj boor xung` rồi nhấn Space. Hai lần gõ `now` lần lượt cho **now** và **nơ**. Từ `test` sau **bánh** thành **tét**. Cặp **bổ xung** tự sửa thành **bổ sung** theo quy tắc có sẵn. Danh sách lựa chọn lúc này vẫn rỗng.
2. Gõ `now`, nhấn **Shift + Esc** để chọn **nơ**. Lưu cấu hình vào thư mục thử riêng, đọc lại từ đĩa rồi áp dụng cấu hình vừa đọc. Gõ lại `now` được **nơ**.
3. Gõ `now` thêm một lần, nhấn **Shift + Esc** để trở về **now**. Kiểm tra cả từ đang nhập và lần gõ kế tiếp đều là **now**. Chuyển sang **E**, gõ `web wweb` và xác nhận cả hai giữ nguyên.
4. Lượt Word ban đầu có một lần không nhận lựa chọn. Đã bổ sung bước đợi xác minh con trỏ khi nhả Shift và kiểm tra lại nếu mẫu trước đã cũ. Chỉ thay khi từ trước con trỏ vẫn khớp. Cả ba ứng dụng đều đạt ở lượt cuối sau thay đổi này.

Đã mở trực tiếp [S-Keys.exe](https://github.com/blackcatyb/S-Keys/releases/download/v1.8.9/S-Keys.exe), đối chiếu phiên bản **1.8.9** trên trang Hỗ trợ, xác nhận V, Telex, nhận diện theo câu, ghi nhớ bằng phím tắt và gõ trong ứng dụng khác đều bật. Danh sách cá nhân thật không chứa dữ liệu thử. Đã thu cửa sổ xuống khay hệ thống.

## Quản lý từ cá nhân

Mở **Cài đặt khác → [Gợi ý](ui-1.8.9/page1.png) → Từ điển Anh – Việt**. Ảnh dưới đây dùng dữ liệu kiểm thử.

![Từ điển cá nhân với các lựa chọn đã nhớ và đã ghim](ui-1.8.9/page12.png)

- **Đã nhớ** là kết quả của một lần chọn rõ ràng bằng Shift + Esc, trước dấu cách. Chỉ từ hợp lệ có hai cách gõ được xét. Có thể chọn lại chiều ngược hoặc xóa riêng dòng đó.
- **Đã ghim** là từ được thêm hoặc lưu thủ công. Có thể nhập từ tiếng Anh ngoài từ điển, sửa chuỗi phím, đổi ngôn ngữ và xóa một dòng. Phím tắt có thể thay đổi lần nhập hiện tại, nhưng không ghi đè lựa chọn ghim. Tìm được theo chuỗi phím hoặc chữ hiển thị.
- Tối đa 2.000 lựa chọn, mỗi chuỗi gồm 2–32 chữ cái A–Z, không phân biệt hoa thường khi tra cứu. S-Keys dành riêng các tổ hợp `ww` đầu từ, `aw`, `ow`, `uw`, `uow`, `dd`. Không ghi nhớ tự động chuỗi viết hoa toàn bộ, mã số, địa chỉ thư điện tử hoặc từ đã được bảo vệ.
- [Cấu hình](../Source/storage.hpp) lưu chuỗi phím và một mã trong mục `[WordLanguages]` của `S-Keys.ini` tại thư mục dữ liệu đã chọn. Mặc định là `D:\AppData\S-Keys`. Mã `E`, `V` là lựa chọn ghim, `e`, `v` là lựa chọn từ phím tắt. Tắt ghi nhớ chỉ dừng việc học thêm. Tắt nhận diện tiếng Anh sẽ tạm dừng áp dụng các lựa chọn này.

## Phạm vi và giới hạn

[Bộ nhận diện](../Source/language.hpp) tích lũy điểm ngôn ngữ của các từ vừa hoàn tất trong câu. Bốn từ gần nhất có trọng số riêng. Hai chuỗi có đuôi `to go to a car` được thử với tiền tố tiếng Anh và tiếng Việt để xác nhận phần xa hơn bốn từ vẫn có tác dụng. Các dấu kết câu, đổi ô, di chuyển con trỏ hoặc chuyển chế độ làm mới trạng thái. [Phiên gõ](../Source/session.hpp) giữ ngữ cảnh ngắn trong bộ nhớ để ghép chữ và gợi ý. Không ghi nội dung cả câu ra đĩa. Điểm ngôn ngữ không tạo quy tắc tự sửa chính tả.

Kết quả dựa trên chữ đã gõ, từ điển và quy tắc cục bộ. Những từ ngắn, từ chuyên ngành, tiếng Việt không dấu và câu đổi ngôn ngữ đột ngột vẫn có thể bị nhận nhầm. Ưu tiên từng từ có hiệu lực chung, chưa tách theo từng cụm. Ghi nhớ qua Shift + Esc dùng trong Telex và Telex giản lược trên bộ gõ thường. TSF thử nghiệm dùng chung nhận diện câu, không truyền từ cá nhân giữa tiến trình. Chưa cài TSF, chưa thử mọi bàn phím vật lý hay trang Chrome.

## Kiểm tra tự động

| Hạng mục | Kết quả |
| --- | --- |
| Lõi, ngữ cảnh, nạp cấu hình cũ, giữ phím và kiểm tra danh sách | 133.505 đạt |
| Giao diện, thêm, sửa, tìm, xóa, tắt và bật lại tùy chọn | 452 đạt |
| Clipboard tách biệt | 97 đạt |
| TSF x86 và x64 trong môi trường thử riêng | Cả hai đạt |
| Telex và VNI, Space rồi Backspace trên 5.000 cặp | 10.000 lượt đạt |
| Đối chiếu tài nguyên trong EXE phát hành | 13/13 khớp từng byte |

EXE có 7.948.800 byte. SHA-256 là `7D63942F6916519BDDF0AADAB1337E3916304D2739DFCCB94037E5F32CF5C9FE`.

**Đề xuất tiếp theo** là ưu tiên theo cụm từ, cho phép đặt ngoại lệ **send now** ngay cả khi đã ghim `now` thành **nơ**.
