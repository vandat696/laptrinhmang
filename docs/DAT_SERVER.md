# Phần của Văn Thành Đạt — server và tài khoản

## Cách trình bày khi demo

Chạy `wsl --exec make run` trong PowerShell tại thư mục dự án. Mở hai tab
[trang chơi](http://127.0.0.1:8080/) và đăng ký hai tài khoản thử.
Người gửi lời mời cầm trắng. Để minh họa chiếu hết, lần lượt đi f2–f3,
e7–e5, g2–g4, d8–h4. Trắng mất 3 điểm và đen được 3 điểm. So sánh log tải
ở hai tab với file trong `logs/`. Trở lại sảnh để xem hạng mới.

Để thử hai máy trên LAN, chạy `make` trong Linux rồi chạy
`./build/chess_server 8080 192.168.1.20` với địa chỉ IPv4 thực của máy Linux.
Máy kia mở cùng địa chỉ và cổng. WSL có thể dùng mạng NAT nên máy khác
không nhất thiết truy cập được qua IP Windows. Mặc định chỉ lắng nghe
trên 127.0.0.1. HTTP chưa mã hóa, chỉ dùng trong môi trường thực hành tin cậy.

## Từ một kết nối đến một nước đi

1. Chương 1, 3 và 4. [main.c](../server/main.c) đọc tham số và nạp tài khoản.
   Trong [network.c](../server/network.c), `socket(AF_INET, SOCK_STREAM, 0)`
   tạo socket TCP IPv4. `inet_pton` chuyển địa chỉ sang dạng nhị phân,
   `htons` đổi thứ tự byte của cổng. `bind` gắn địa chỉ, `listen` chờ kết nối.
   `accept` trả về socket mới và địa chỉ đối thủ dùng trong log.
2. Chương 7. Mỗi vòng lặp tạo lại hai tập `fd_set` vì `select` sửa các tập này.
   Socket nghe và client chờ dữ liệu nằm trong tập đọc. Client còn dữ liệu
   phải gửi nằm trong tập ghi. `select` chờ tối đa 250 ms để server vẫn kiểm tra
   đồng hồ và phiên khi không có gói tin. Socket dùng O_NONBLOCK.
3. Chương 4. Ví dụ, lần đọc đầu chỉ nhận được một phần header và lần sau
   nhận phần còn lại kèm hai yêu cầu. `processInput` tìm dòng trống
   `\r\n\r\n`, đọc Content-Length theo byte và chờ đủ thân yêu cầu.
   Sau khi lấy một yêu cầu, `memmove` giữ phần dư ở đầu bộ đệm.
   Nếu `send` chỉ gửi được 300 trong 500 byte, trường `sent` bằng 300.
   Lần ghi tiếp theo bắt đầu từ byte thứ 301. Khi gửi xong mới xử lý yêu cầu kế tiếp.
4. [network.js](../client/network.js) gửi POST tới `/api/room/move?id=…&move=e2e4`.
   Server tra phiên qua header `X-Session`, lấy người gửi từ phiên, đối chiếu mã
   trận rồi gọi [room.c](../server/room.c), [game.c](../server/game.c) và
   [chess.c](../server/chess.c). Server xác định lượt và kiểm tra luật.
   [protocol.c](../server/protocol.c) tạo JSON trả trạng thái bàn cờ.
   Hai trình duyệt hỏi trạng thái ván mỗi 500 ms và sảnh mỗi 750 ms.
5. Chương 2. Khi kết thúc, `game.c` gọi hàm cập nhật điểm của từng bên đúng
   một lần. `refreshAccounts` cập nhật mảng và hạng. `accountsFlush` ghi cả
   hai điểm vào file tạm, đóng file rồi đổi tên. Log do [log.c](../server/log.c)
   tạo chứa thời điểm, IP hai bên, nước đi, kết quả và lý do kết thúc.

6. Chương 6. Khi lưu thành công, JSON kết quả có `logSaved` và `logSize`.
   Mỗi tab tự gọi `GET /api/room/log?id=…` kèm `X-Session`. Server kiểm tra
   phiên đăng nhập và đối chiếu tên tài khoản với WHITE hoặc BLACK trong
   chính file được mở. Hai bên có thể tải lại từ lịch sử. Server gửi header
   `Content-Length`. Sau khi gửi xong mỗi khối, server đọc tiếp tối đa 4096 byte.
   Client đối chiếu độ dài với kích thước Blob trước khi cho xem và lưu.
   Nếu ghi đĩa thất bại, JSON mang theo bản sao log trong bộ nhớ.

Một vòng lặp xử lý tuần tự các sự kiện của nhiều socket. Tài khoản và ván
được dùng chung trong một tiến trình nên không cần đồng bộ bằng mutex hay
chia sẻ bộ nhớ giữa các tiến trình. Đổi lại, thao tác băm mật khẩu và ghi
file đồng bộ có thể làm các client khác phải chờ ngắn hạn.

## Tài khoản và phiên

- [auth.js](../client/auth.js) gửi tên và mật khẩu cách nhau bằng một ký tự
  xuống dòng trong thân POST tới `/api/register` hoặc `/api/login`.
  [account.c](../server/account.c) kiểm tra lại dữ liệu, dùng yescrypt qua
  libcrypt và lưu tên, chuỗi băm có salt, điểm trong `data/accounts.txt`.
  Tên phân biệt hoa thường, dài 3–24 ký tự và tối đa 31 byte UTF-8.
- Đăng ký thành công cũng mở phiên. Server sinh 16 byte ngẫu nhiên, trả về
  32 ký tự hex. Trình duyệt giữ khóa trong bộ nhớ từng tab. Một phiên có thể
  dùng nhiều kết nối TCP. Đóng socket HTTP không đồng nghĩa với đăng xuất.
- Đăng nhập sai trả 401. Trùng tên hoặc đang có phiên trả 409. Sảnh đầy trả 503. Phiên cũ không thể vào lại sảnh sau khi đăng xuất. Tải lại hoặc đóng
  trang sẽ gửi lệnh rời. Nếu mất mạng đột ngột, phiên hết hạn sau 120 giây
  không gửi yêu cầu. Rời khi đang chơi tính là thua nếu ván chưa kết thúc.
- Mặc định có tối đa 1024 tài khoản, 16 phiên và 128 socket. Tài khoản mới
  có 0 điểm, có thể âm. Xếp theo điểm giảm dần trên toàn bộ tài khoản,
  bằng điểm thì ưu tiên đăng ký trước. Chênh 10 bậc được mời, 11 bậc bị chặn.
  Lời mời hết hạn sau 60 giây. Server chính cố định 5 phút mỗi bên.
- Dữ liệu tài khoản và log tồn tại sau khi tắt chương trình. Phiên và ván
  đang chơi chỉ nằm trong RAM. Chỉ chạy một server chính trên cùng kho dữ liệu.

## Kiểm chứng theo thang điểm

| Tiêu chí                   | Mã cần giải thích                               | Cách thử                                                 |
| -------------------------- | ----------------------------------------------- | -------------------------------------------------------- |
| Truyền dòng, 1 điểm        | `processInput`, `transfer`                      | Cắt giữa header và thân, gộp hai yêu cầu vào một lần gửi |
| I/O socket, 2 điểm         | `listenTcp`, `acceptClient`, `serverRun`        | Để một kết nối gửi dở, kết nối khác vẫn nhận phản hồi    |
| Tài khoản, 2 điểm          | `accountsLoad`, `authenticate`, `accountsFlush` | Đăng ký trùng, khởi động lại, kiểm tra điểm và hạng      |
| Đăng nhập và phiên, 2 điểm | `roomOpen`, `roomFind`, `roomLeave`, `roomTick` | Sai mật khẩu, đăng nhập kép, khóa cũ, hết hạn, sảnh đầy  |

Chạy `wsl --exec make test` để chạy các ca C và [kiểm thử TCP](../tests/test_server.py).
[Kiểm thử Edge](../tests/account_browser.cjs) cần Node.js, playwright-core và Edge.
Sau khi biên dịch bằng Make, chạy `python3 tests/online_server.py` trong môi trường
có Node.js và Edge để mở server thử ở cổng trống. Bài thử tạo ba tài khoản và
so sánh log trên đĩa với hai bản tải về. Trên Windows có thể dùng
[script PowerShell](../README.md#chạy-server-chính-bằng-msys2-trên-windows).
Bài Edge chạy riêng với `make test`.
