# Đối chiếu yêu cầu ngày 17/12/2026

Nguồn nghiệm thu là yêu cầu và bảng 20 điểm trong PROJECT_NOTES.md.
Đã đọc mã nguồn hiện tại và chạy make test cùng tests/test_acceptance.py
trên Linux/WSL, dùng TCP localhost, tài khoản và log trong thư mục tạm.
Đây là đánh giá kỹ thuật, không dự đoán điểm giảng viên.

| STT | Tiêu chí              | Điểm | Kết quả và phạm vi                                                                                                                                               |
| --- | --------------------- | ---- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1   | Truyền dòng           | 1    | Qua bài thử chia header, chia thân, gộp hai yêu cầu, giữ phần dư. Có vòng gửi theo số byte thực gửi. Chưa ép hệ điều hành tạo mọi trường hợp gửi thiếu dưới tải. |
| 2   | Vào/ra socket         | 2    | Có socket, bind, listen, accept, select, O_NONBLOCK. Client gửi dở không ngăn kết nối khác được phản hồi. Chưa đo tải hoặc LAN.                                  |
| 3   | Đăng ký và tài khoản  | 2    | Qua đăng ký hợp lệ, dữ liệu sai, trùng tên, sảnh đầy, lưu file và khởi động lại. Mật khẩu lưu dạng băm.                                                          |
| 4   | Đăng nhập và phiên    | 2    | Qua mật khẩu sai, đăng nhập trùng, đăng xuất, khóa cũ, phiên mới. Hết hạn 120 giây được kiểm tra bằng thời gian giả lập trong bài C dùng chung.                  |
| 5   | Danh sách sẵn sàng    | 2    | Danh sách loại bản thân và người đang chơi. Qua bài thử tài khoản thứ ba quan sát. Người xem kết quả chỉ sẵn sàng lại sau khi quay về sảnh.                      |
| 6   | Chuyển thách đấu      | 2    | Qua lời mời giữa phiên thật, chênh hạng 10/11 trên toàn bộ tài khoản, kể cả offline.                                                                             |
| 7   | Nhận/từ chối          | 1    | Qua chấp nhận, từ chối, hủy và người thứ ba trả lời trái phép. Module sảnh có bài thử lời mời cạnh tranh và hết hạn.                                             |
| 8   | Chuyển nước đi        | 2    | Qua ván chiếu hết trên server chính, nước sai lượt bị từ chối và hai bên đọc chung trạng thái.                                                                   |
| 9   | Kiểm tra luật         | 1    | Qua bộ C có nhập thành, bắt tốt qua đường, phong cấp, an toàn vua và perft. Không khẳng định bao phủ mọi thế cờ.                                                 |
| 10  | Xác định kết quả      | 1    | Qua chiếu hết, đầu hàng, hòa lặp ba lần và hết giờ trên server chính. Hòa thế chết phức tạp chưa đầy đủ.                                                         |
| 11  | Ghi log               | 1    | File có START, END, WHITE/BLACK kèm IP, MOVES, RESULT, REASON. Log có nước đi đúng thứ tự. IP thực nghiệm hiện đều là loopback.                                  |
| 12  | Chuyển kết quả và log | 2    | Hai phiên nhận kết quả và nội dung log khớp file server từng byte. Chưa bảo đảm phục hồi sau mất phiên và chưa có xác nhận trình duyệt đã nhận log.              |
| 13  | Xin ngừng             | 1    | Qua đầu hàng, điểm -3/+3, quay về sảnh và tạo ván với đối thủ khác.                                                                                              |

Yêu cầu bổ sung về đồng hồ cũng có bằng chứng. Mặc định mỗi bên 20 phút,
chọn được thời lượng khác, chỉ bên đến lượt bị trừ và hết giờ bị xử thua.
Popup kết quả có trong giao diện. Lần rà soát này chưa chạy lại Edge,
nên không coi bài thử API là bằng chứng giao diện mới.

## Những giới hạn cần xử lý hoặc chấp nhận trước khi nộp

- server/chess.c, deadMaterial chỉ nhận diện một số dạng thế chết.
  Cần thống nhất phạm vi luật cờ được nghiệm thu. Không tuyên bố đầy đủ mọi luật.
- server/room.c, deliver chỉ sao chép log vào bộ nhớ trận. Các cờ white_sent
  và black_sent trong game.c vì vậy không chứng minh đã truyền tới trình duyệt.
  Yêu cầu state sau đó mới thực sự trả log qua HTTP. Người chơi còn phiên
  có thể hỏi lại, nhưng sau rời hoặc hết phiên chưa có API lấy lịch sử log.
  Các bài thử thành công trong điều kiện kết nối bình thường.
- Người đã kết thúc trận vẫn mang in_game cho tới khi quay lại sảnh.
  Nếu yêu cầu danh sách sẵn sàng được hiểu là mọi người online và ván đã kết thúc
  đều phải xuất hiện ngay, cần điều chỉnh chính sách này.
- Ván và phiên không được lưu khi server tắt. Đề được cung cấp không bắt buộc
  khôi phục ván sau khởi động lại.
- Chưa thử hai máy vật lý qua LAN và IP khác nhau trong log.
- HTTP polling là thiết kế đang dùng. Đề được cung cấp yêu cầu lập trình mạng C,
  không ghi bắt buộc WebSocket hay giao thức riêng. Nếu có bổ sung của thầy,
  phải đối chiếu thêm.

## Bằng chứng đã chạy

- make test qua 333.364 phép kiểm tra Minh, bài vòng đời trận của Duy,
  bài tích hợp dùng chung và bài TCP server chính.
- python3 tests/test_acceptance.py qua từ chối, hủy, hòa không đổi điểm,
  đầu hàng, đổi đối thủ, đồng hồ, hết giờ và so byte log hai bên.
- Bài acceptance tự chạy thêm tests/test_server.py với dữ liệu tạm trước
  các tình huống bổ sung. Các lượt này không dùng tài khoản thực của người dùng.

Tài liệu tiến độ phase trước tích hợp vẫn có các dòng nói thiếu server hoặc tài khoản.
Đánh giá này dùng mã hiện tại và bằng chứng chạy ngày 17/12/2026.
