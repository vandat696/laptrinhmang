# Cấu trúc dự án cờ vua

Server C xử lý tài khoản, lời mời, luật cờ và kết quả. Trình duyệt gửi yêu cầu HTTP qua TCP và hiển thị trạng thái server trả về. Xem [cách chạy và kiểm thử](../README.md).

## Thư mục và mã nguồn

```text
Laptrinhmang/
├── server/
│   ├── main.c        # Đọc tham số, nạp tài khoản và khởi động server
│   ├── server.h      # Struct, hằng số và khai báo hàm
│   ├── network.c     # Socket TCP, vòng lặp select và HTTP
│   ├── protocol.c    # Dựng phản hồi JSON
│   ├── room.c        # Phiên, ghép trận và đồng hồ
│   ├── history.c     # Lịch sử trận và xem lại
│   ├── account.c     # Tài khoản, phiên, điểm và xếp hạng
│   ├── lobby.c, lobby.h  # Danh sách sẵn sàng và thách đấu
│   ├── game.c        # Quản lý ván, nước đi và kết thúc
│   ├── chess.c, chess.h  # Bàn cờ, luật đi và kết quả theo luật
│   └── log.c         # Ghi và gửi file log
├── client/           # Giao diện và kết nối tới server
├── res/              # Quân cờ và theme người dùng lựa chọn
│   ├── icons/        # Biểu tượng giao diện
│   ├── pieces/       # Hình quân Trắng và Đen trong white/, black/
│   └── themes/       # Hình nền, bàn cờ và mẫu giao diện
├── data/             # Tài khoản và điểm
├── logs/             # File log các trận đấu
├── tests/            # Kiểm thử và server thử độc lập
├── docs/             # Yêu cầu, kiến thức và thiết kế
├── output/           # Bản phác thảo giao diện hiện có
├── README.md
├── Makefile
└── PROJECT_NOTES.md
```

Thư mục `build/` nằm ngoài Git. Trên Windows, các script có thể dùng trình biên dịch trong `build/posix-qa/` và Playwright trong `build/browser-qa/`. Giữ hai thư mục này khi dọn các tệp thực thi.

## Trách nhiệm các file server

| File      | Nhiệm vụ                                                                                                       |
| --------- | -------------------------------------------------------------------------------------------------------------- |
| main.c | Đọc cổng và địa chỉ IPv4, nạp tài khoản, gọi `serverRun()` |
| server.h | Kết hợp `chess.h` và `lobby.h` với các khai báo chung của server |
| protocol.c | Tạo dữ liệu JSON cho client, gồm trạng thái bàn cờ và nước đi hợp lệ |
| room.c | Quản lý phiên, kết nối lời mời với trận đấu, trừ giờ và cập nhật điểm |
| history.c | Đọc log, phân trang lịch sử và cho hai người chơi xem lại ván |
| network.c | Tạo và đóng socket, gửi/nhận, nhận diện thông điệp đầy đủ, giữ dữ liệu còn thiếu và xử lý gửi chưa hết         |
| account.c | Đăng ký, đăng nhập, quản lý phiên, đọc/ghi tài khoản và điểm, tính thứ hạng                                    |
| lobby.c   | Danh sách sẵn sàng, giới hạn thách đấu 10 bậc, chuyển/nhận/từ chối lời mời và gọi tạo trận khi nhận lời hợp lệ |
| game.c    | Tạo ván, kiểm tra người chơi/lượt, chuyển nước đi, xin ngừng và điều phối kết thúc trận                        |
| chess.c   | Khởi tạo bàn cờ, kiểm tra và áp dụng nước đi, phát hiện thắng/thua/hòa theo phạm vi luật thống nhất            |
| log.c     | Ghi bắt đầu, kết thúc, IP hai bên, lịch sử nước đi và gửi log cho hai client                                   |

`chess.h` và `lobby.h` khai báo hai phần độc lập. Bộ `tests/test_chess_and_lobby.c` có thể chạy trực tiếp với `chess.c` và `lobby.c`. Khi chơi qua mạng, `room.c` điều phối trận đấu, `game.c` gọi các hàm luật cờ và ghi log. Kết quả chính thức do server quyết định.

Phân công chủ file và màn hình client nằm trong [kế hoạch nhóm](TEAM_PLAN.md). Đạt phụ trách mạng server/tài khoản, Minh phụ trách mạng client/sảnh/luật, Duy phụ trách mạng ván đấu/truyền log. Mỗi người có phần giao diện và báo cáo tương ứng.

## Client và dữ liệu

- Các tệp trong `client/` xử lý tài khoản, sảnh, bàn cờ, kết quả và lịch sử. `network.js` gửi yêu cầu bằng Fetch.
- Server chính chạy trên cổng 8080 theo mặc định. Mỗi bên có 5 phút. Bản thử độc lập trên cổng 8020 có bàn tự chơi tại `/lab`, mặc định 20 phút mỗi bên và cho phép chỉnh giờ.
- `tests/` chứa server thử, bài kiểm tra C, HTTP và kịch bản trình duyệt. Trang thử `/preview` dùng `output/chess-desktop-preview.html` và [tài nguyên giao diện](../res/README.md).
- Giữ `data/accounts.txt` và `logs/match_*.log` khi chuyển máy để giữ điểm và lịch sử. Git bỏ qua các tệp dữ liệu này.

## Cách viết code

- Ưu tiên struct, mảng có giới hạn rõ ràng và các hàm có nhiệm vụ cụ thể.
- Server dùng `select()` với socket không chặn để phục vụ nhiều client.
- Giao thức dễ đọc, có quy tắc xác định ranh giới thông điệp. Vẫn xử lý nhận thiếu/gộp, gửi thiếu và lỗi kết nối.
- Kiểm tra các luồng chính bằng hai hoặc nhiều tài khoản và bổ sung kiểm thử tự động khi cần.

## Rà soát theo đề bài và môn học

Xem [bảng đối chiếu 13 tiêu chí và kết quả thử nghiệm](ACCEPTANCE_2026_12_17.md) và [phạm vi luật cờ](CHESS_LAB.md).

| Nhóm tiêu chí                                     |      Điểm | Nơi phụ trách                                              |
| ------------------------------------------------- | --------: | ---------------------------------------------------------- |
| Truyền dòng và vào/ra socket                      |     1 + 2 | main.c, network.c                                          |
| Đăng ký, quản lý tài khoản, đăng nhập và phiên    |     2 + 2 | account.c                                                  |
| Danh sách người chơi sẵn sàng                     |         2 | lobby.c phối hợp account.c và game.c                       |
| Chuyển lời thách đấu, nhận và từ chối             |     2 + 1 | lobby.c, dùng thứ hạng từ account.c và tạo trận qua game.c |
| Chuyển nước đi, kiểm tra hợp lệ, xác định kết quả | 2 + 1 + 1 | game.c, chess.c, network.c                                 |
| Ghi log, chuyển kết quả và log                    |     1 + 2 | log.c, game.c, network.c                                   |
| Xin ngừng ván cờ                                  |         1 | game.c phối hợp account.c và log.c                         |

## Khi chạy demo

1. Dùng hai tài khoản, thử từ chối và nhận lời mời. Kiểm tra cả khoảng cách 10 và 11 bậc trên bảng xếp hạng.
2. Thử đi sai lượt, đi một nước hợp lệ, sau đó kết thúc bằng đầu hàng hoặc hết giờ. Đối chiếu kết quả và điểm của hai bên.
3. Tải log từ cả hai trình duyệt và xem lại ván trong lịch sử. Chạy bộ kiểm thử TCP để kiểm tra yêu cầu bị chia nhỏ hoặc gộp trên cùng kết nối.
