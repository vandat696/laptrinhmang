# Cấu trúc ứng dụng cờ vua trực tuyến

Máy chủ C phục vụ trang `/play` và API HTTP/1.1 qua TCP IPv4. Trình duyệt dùng Fetch API. Xem [hướng dẫn chạy](../README.md) và [cơ chế socket](DAT_SERVER.md).

## Cây thư mục

```text
Laptrinhmang/
├── client/   Giao diện HTML, CSS và JavaScript
├── server/   10 file C và 3 header
├── res/      Hình quân cờ và biểu tượng
├── data/     accounts.txt
├── logs/     match_<id>.log
├── tests/    Kiểm thử C, Python, Edge và server thực hành
├── docs/     Tài liệu và bài trình bày
├── output/   Bản phác thảo giao diện
├── build/    Chương trình và dữ liệu kiểm thử sinh khi biên dịch
└── Makefile  Biên dịch, chạy và kiểm thử
```

## Chạy thử và lưu dữ liệu

- Server chính dùng cổng 8080. Bản thử độc lập dùng cổng 8020 và có bàn tự chơi tại `/lab`, mặc định 20 phút mỗi bên, có thể chỉnh trước khi chơi.
- Bộ `tests/test_chess_and_lobby.c` chạy độc lập với `chess.c` và `lobby.c`. Trên Windows dùng `tests/run_chess_and_lobby.ps1`. Trên Linux hoặc WSL dùng `sh tests/run_chess_and_lobby.sh`.
- Giữ `data/accounts.txt` và `logs/match_*.log` để bảo toàn điểm và lịch sử khi chuyển máy. Trang `/preview` của server thử dùng `output/chess-desktop-preview.html`.
- Trên Windows, `build/posix-qa/` chứa trình biên dịch cục bộ và `build/browser-qa/` chứa Playwright nếu đã cài theo README. Hai thư mục này nằm ngoài Git.

## Vai trò của từng file trong server/

| File | Nhiệm vụ |
| --- | --- |
| main.c | Đọc IP và cổng, nạp tài khoản, gọi serverRun. |
| network.c | Quản lý socket không chặn bằng select, tách yêu cầu HTTP, định tuyến và gửi phản hồi, kể cả file log. |
| protocol.c | Đọc tham số và tạo JSON cho sảnh, bàn cờ, kết quả. |
| account.c | Đăng ký, xác thực, băm mật khẩu, lưu điểm và tính thứ hạng. |
| room.c | Quản lý phiên, phòng đấu, đồng hồ và kết nối các hàm xử lý sảnh với ván đấu. |
| lobby.c | Lọc người sẵn sàng, kiểm tra chênh lệch hạng, tạo và xử lý lời mời. |
| game.c | Kiểm tra lượt, cập nhật diễn biến, chốt kết quả và tính thay đổi điểm một lần. |
| chess.c | Áp dụng luật, sinh nước hợp lệ, đánh giá thế cờ và tạo ký hiệu SAN. |
| log.c | Tạo nội dung log và ghi file khi ván kết thúc. |
| history.c | Kiểm tra quyền xem, đọc các ván đã lưu và dựng lại nước đi. |
| server.h | Khai báo ChessGame, RoomSession, RoomMatch, MatchLog và các hàm chung. |
| chess.h | Khai báo ChessPosition, ChessMove, ChessHistory, ChessStatus và các hàm luật cờ. |
| lobby.h | Khai báo LobbyPlayer, LobbyInvite, Lobby và các hàm xử lý sảnh. |

## Luồng xử lý trên /play

1. Máy chủ đọc đủ header và số byte do Content-Length quy định. Bộ đệm giữ phần dư cho yêu cầu sau. Khi gửi thiếu, máy chủ tiếp tục từ vị trí đã gửi.
2. Đăng ký hoặc đăng nhập thành công tạo một phiên. Trình duyệt gửi khóa qua X-Session. Phiên hết hạn sau 120 giây không hoạt động.
3. Sảnh hỏi danh sách mỗi 750 ms. Tài khoản bắt đầu ở 0 điểm. Bảng hạng tính cả người ngoại tuyến và ưu tiên đăng ký trước khi bằng điểm. Máy chủ kiểm tra chênh lệch tối đa 10 bậc cả khi mời và nhận lời.
4. Hai phiên tham chiếu cùng một RoomMatch. Mỗi bên có 5 phút. Trình duyệt gửi tọa độ qua move và hỏi state mỗi 500 ms trong ván. Máy chủ lưu tọa độ trong moves và ký hiệu SAN trong san. Giao diện ghép các nước Trắng và Đen thành từng hàng.
5. Khi ván kết thúc, máy chủ cập nhật điểm thắng +3, hòa 0, thua −3. Người đầu hàng bị xử thua. Sau khi xem kết quả, lệnh back đưa người chơi về sảnh.
6. gamePrepareResults ghi log và gọi cacheMatchLog để giữ bản sao dùng chung trong RAM. white_result_ready và black_result_ready ghi nhận kết quả xử lý nội bộ. Mỗi trình duyệt tự tải file đã lưu bằng GET /api/room/log?id=… trước khi về sảnh. Máy chủ kiểm tra phiên và ván, gửi từng khối tối đa 4.096 byte. Trình duyệt kiểm tra độ dài trước khi cho lưu. Nếu ghi đĩa lỗi, phản hồi JSON có thể chứa bản sao log.
7. Hai người tham gia có thể xem lại ván sau khi đăng nhập lại. history.c áp dụng các tọa độ trong log để tạo lại ký hiệu SAN và các ô thay đổi. Mỗi trang lịch sử có tối đa 20 ván.

## Đối chiếu thang điểm

| Nhóm tiêu chí | Điểm | File chính |
| --- | --- | --- |
| Truyền dòng và vào/ra socket | 1 + 2 | network.c |
| Đăng ký, quản lý tài khoản, đăng nhập và phiên | 2 + 2 | account.c, room.c |
| Danh sách người chơi sẵn sàng | 2 | lobby.c, room.c, protocol.c |
| Chuyển lời thách đấu, nhận và từ chối | 2 + 1 | lobby.c, room.c |
| Chuyển nước đi, kiểm tra hợp lệ, xác định kết quả | 2 + 1 + 1 | network.c, protocol.c, room.c, game.c, chess.c |
| Ghi log, chuyển kết quả và log | 1 + 2 | log.c, game.c, protocol.c, network.c |
| Xin ngừng ván cờ | 1 | room.c, game.c |

Các bài thử dùng dữ liệu riêng. Chạy `make test` và `python3 tests/test_acceptance.py` trong Linux hoặc WSL. Bài thử trình duyệt dùng `tests/online_server.py` và `tests/account_browser.cjs` trong môi trường có Node.js, Playwright và Edge.

## Khi chạy demo

1. Dùng hai tài khoản, thử từ chối và nhận lời mời. Kiểm tra cả khoảng cách 10 và 11 bậc trên bảng xếp hạng.
2. Thử đi sai lượt, đi một nước hợp lệ, sau đó kết thúc bằng đầu hàng hoặc hết giờ. Đối chiếu kết quả và điểm của hai bên.
3. Tải log từ cả hai trình duyệt và xem lại ván trong lịch sử. Chạy bộ kiểm thử TCP để kiểm tra yêu cầu bị chia nhỏ hoặc gộp trên cùng kết nối.
