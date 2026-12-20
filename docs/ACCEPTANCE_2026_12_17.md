# Đối chiếu yêu cầu ngày 17/12/2026

Đối chiếu [đề bài và thang 20 điểm](../PROJECT_NOTES.md) với mã trên
`minh_work` sau khi ghép `main` tại `5d57cff`. Nhóm đã ghi nhận kết quả
Linux/WSL ở bản trước. Lượt bổ sung của Minh dùng Windows, MSYS2, TCP
localhost và Edge. Tài khoản và log thử được tạo trong thư mục riêng.

| STT | Tiêu chí              | Điểm | Kết quả và phạm vi |
| --- | --------------------- | ---- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1   | Truyền dòng           | 1    | Qua bài thử chia header, chia thân, gộp hai yêu cầu, giữ phần dư. Có vòng gửi theo số byte thực gửi. Chưa ép hệ điều hành tạo mọi trường hợp gửi thiếu dưới tải. |
| 2   | Vào/ra socket         | 2    | Có socket, bind, listen, accept, select, O_NONBLOCK. Client gửi dở không ngăn kết nối khác được phản hồi. Chưa đo tải hoặc LAN. |
| 3   | Đăng ký và tài khoản  | 2    | Qua đăng ký hợp lệ, dữ liệu sai, trùng tên, sảnh đầy, lưu file và khởi động lại. Mật khẩu lưu dạng băm. |
| 4   | Đăng nhập và phiên    | 2    | Qua mật khẩu sai, đăng nhập trùng, đăng xuất, khóa cũ, phiên mới. Hết hạn 120 giây được kiểm tra bằng thời gian giả lập trong bài C dùng chung. |
| 5   | Danh sách sẵn sàng    | 2    | API chỉ trả đối thủ sẵn sàng trong `players`. Bảng hạng hiển thị cả bản thân, người bận và offline. Đã thử ba tài khoản, chỉ cho thách đấu người sẵn sàng. |
| 6   | Chuyển thách đấu      | 2    | Đã thử chênh 10/11 trên 13 tài khoản, 9 offline. Khi hạng thay đổi trong lúc chờ, server kiểm tra lại lúc nhận. |
| 7   | Nhận/từ chối          | 1    | Qua chấp nhận, từ chối, hủy và người thứ ba trả lời trái phép. Edge chọn đúng ID khi hai người cùng mời người đang xem lịch sử. Nút của lời mời đã xử lý bị vô hiệu hóa. |
| 8   | Chuyển nước đi        | 2    | Qua ván chiếu hết trên server chính, nước sai lượt bị từ chối và hai bên đọc chung trạng thái. |
| 9   | Kiểm tra luật         | 1    | Qua bộ C có nhập thành, bắt tốt qua đường, phong cấp, an toàn vua và perft. Không khẳng định bao phủ mọi thế cờ. |
| 10  | Xác định kết quả      | 1    | Server chính đã thử chiếu hết, đầu hàng và hòa lặp ba lần. Đã kiểm tra hết giờ ở bản lab. Còn giới hạn ở thế chết phức tạp. |
| 11  | Ghi log               | 1    | Log có thời gian, tên, IP loopback, nước đi, kết quả và lý do. Sau khởi động lại, 21 ván hiển thị đúng thứ tự trong hai trang. |
| 12  | Chuyển kết quả và log | 2    | Hai bản tải từ Edge khớp từng byte với file server. Sau đăng nhập lại có thể xem lại ván. Client chưa gửi xác nhận tải file cho server. |
| 13  | Xin ngừng             | 1    | Qua đầu hàng, điểm -3/+3, quay về sảnh và tạo ván với đối thủ khác. |

**Đồng hồ.** `/play` cố định 5 phút mỗi bên theo server chính. Bài TCP
xác nhận gửi yêu cầu 6 giây vẫn nhận 300.000 ms và chỉ đồng hồ bên đến lượt
chạy. Trong `/lab`, mỗi bên mặc định 20 phút, có thể chỉnh trước ván.
Đã thử popup, hết giờ và đầu hàng trên Edge ở bản lab.

## Những giới hạn cần xử lý hoặc chấp nhận trước khi nộp

- server/chess.c, deadMaterial chỉ nhận diện một số dạng thế chết.
  Cần thống nhất phạm vi luật cờ được nghiệm thu. Không tuyên bố đầy đủ mọi luật.
- server/room.c, deliver chỉ sao chép log vào bộ nhớ trận. Các cờ white_sent
  và black_sent trong game.c vì vậy không chứng minh đã truyền tới trình duyệt.
  Yêu cầu state sau đó mới thực sự trả log qua HTTP. Người chơi còn phiên
  có thể hỏi lại. Sau đăng nhập lại, `/api/room/history` cho phép hai người
  xem diễn biến và kết quả. Chưa hỗ trợ tải lại log gốc từ lịch sử.
- Người đã kết thúc trận vẫn mang in_game cho tới khi quay lại sảnh.
  Nếu yêu cầu danh sách sẵn sàng được hiểu là mọi người online và ván đã kết thúc
  đều phải xuất hiện ngay, cần điều chỉnh chính sách này.
- Ván và phiên không được lưu khi server tắt. Đề được cung cấp không bắt buộc
  khôi phục ván sau khởi động lại.
- Chưa thử hai máy vật lý qua LAN và IP khác nhau trong log.
- HTTP polling là thiết kế đang dùng. Đề được cung cấp yêu cầu lập trình mạng C,
  không ghi bắt buộc WebSocket hay giao thức riêng. Nếu có bổ sung của thầy,
  phải đối chiếu thêm.

## Kết quả bổ sung trên máy Minh

| Bản chạy | Cách kiểm tra | Kết quả |
| --- | --- | --- |
| `4f29293` | Hai vòng `tests/run_review.ps1`, lần lượt `-O2` và `-O0 -g` | Mỗi vòng qua 333.364 phép kiểm tra Minh, bộ C của Duy, tích hợp, 38 ca HTTP và 5 bộ Edge. |
| `31aee16` | Biên dịch lại `room.c` cùng bộ tích hợp C và server lab ở `-O2` và `-O0` | Cả hai vòng đạt, gồm hai ván cách nhau 137 ms và 38 ca HTTP mỗi vòng. |
| Server chính đã sửa thời gian | Hai lượt `tests/run_online.ps1 -Test` | Đạt TCP, nghiệm thu bổ sung, lịch sử và ba phiên Edge. Hai bản tải log trùng với file C. |

Bài phân trang từng thất bại do làm tròn thời điểm bắt đầu từng ván đến giây.
Server dùng chung một mốc thời gian và tính khoảng cách giữa các ván theo mili giây.
Sau khi tạo 21 ván và khởi động lại server, hai người chơi đều thấy 20 ván mới
và 1 ván cũ, đúng thứ tự. Tài khoản thứ ba không thấy ván nào và không mở được
ván đầu hoặc cuối qua ID. Không sửa các file log đã có.

Xem [lệnh chạy](../README.md#chạy-server-chính-bằng-msys2-trên-windows) và
[kịch bản LAN](MINH_PROGRESS.md#cách-nghiệm-thu-phase-29-trên-lan-chưa-chạy).
**Chưa nghiệm thu trên hai máy vật lý.** Cần ghi lại IP thực, thử ngắt kết nối
rồi nối lại, so điểm sau đăng nhập và đối chiếu log của cả hai máy.
