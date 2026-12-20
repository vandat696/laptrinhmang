# Phần việc Đặng Hoàng Minh

Tình trạng mã nguồn trên nhánh `minh_work` sau khi loại bỏ thử nghiệm TCP cũ.
Theo [phân công](TEAM_PLAN.md), Minh phụ trách mạng client, danh sách sẵn sàng,
thách đấu, luật cờ và giao diện sảnh; nhóm tiêu chí chính tương ứng khoảng 7/20 điểm.

## Đối chiếu ngày 17/12/2026

Đã cập nhật `minh_work` theo `main` tại `5d57cff`. Server chính phục vụ
`/play` trên cổng 8080. Trang `/lobby` trên cổng 8020 vẫn là môi trường thử riêng.
Xem [hướng dẫn chạy](../README.md), [phần server của Đạt](DAT_SERVER.md) và
[đánh giá trước khi có server chính](MINH_REVIEW_PHASE_24.md).

| Phase | Đầu việc | Minh chứng hoặc điều kiện còn thiếu |
| --- | --- | --- |
| 26 | Kết nối client với server chính | Đã kiểm tra phiên từ `/api/login` và `/api/register`. Client đợi phản hồi khi đăng xuất, báo khi chưa xác nhận được hoặc phiên hết hạn. |
| 27 | Sảnh, hạng tài khoản và lời mời | Kiểm tra 13 tài khoản, 9 offline. Lời mời hợp lệ ở chênh 10 bậc bị từ chối nếu khi nhận đã lệch 11. |
| 28 | Chơi bằng tài khoản qua TCP | Ba phiên Edge riêng. Thử từ chối, nhận lời, ván 5 phút, đi quân, đầu hàng, tải log, trở về sảnh và đăng nhập lại. |
| 29 | Thử mất mạng và nhiều máy | Trên một máy đã ngắt yêu cầu lấy sảnh và bàn, khôi phục, kiểm tra 3 phiên và đối chiếu byte log. Hai thiết bị trên LAN, máy Linux dự kiến demo **(còn thiếu)**. |
| 29.2 | Lời mời và thông báo | Nhận hai lời mời khi đang xem lịch sử, chọn và từ chối đúng người, nhận lời còn lại. Đổi tài khoản xóa thông báo và bàn phát lại trong tab. |
| 29.3 | Thứ tự lịch sử | Đã sửa lỗi đảo thứ tự khi các ván bắt đầu cùng giây. Đã thử 21 ván và quyền truy cập sau khi khởi động lại. |
| 30 | Đánh giá và tổng hợp báo cáo | Đã [đối chiếu 13 tiêu chí](ACCEPTANCE_2026_12_17.md). Đặc tả chung, phần báo cáo của Duy và minh chứng trên hai máy dự kiến demo **(còn thiếu)**. |

### Hoạt động trên server chính

- Mỗi tab giữ khóa phiên trong bộ nhớ, gửi qua `X-Session`. Đăng nhập lại tạo
  phiên mới. Thứ hạng tính cả tài khoản offline, ưu tiên đăng ký trước khi bằng điểm.
  Danh sách đối thủ chỉ gồm người khác đã đăng nhập và đang sẵn sàng.
- Khi đăng xuất, trình duyệt xóa tên, danh sách đối thủ, bàn cờ, kết quả và
  bản log trong tab. Nếu mất mạng hoàn toàn, biểu mẫu đăng nhập và cảnh báo
  vẫn hiện tại chỗ. Phiên trên server có thể còn hiệu lực đến khi hết hạn.
  Bài Edge trong `tests/account_browser.cjs` thử đổi tài khoản sau khi có mạng lại.
- Server quyết định nước đi, điểm và thời gian. Mất một lần cập nhật, trình duyệt
  hỏi lại. Nếu hết phiên 120 giây, người chơi cần đăng nhập lại. Rời phiên khi
  đang chơi tính là đầu hàng. Chưa hỗ trợ nối lại ván sau khi phiên đã hết.
- Giới hạn luật vẫn cần nhóm chốt gồm thế chết phức tạp và yêu cầu hòa
  dựa trên nước dự kiến.

### Lịch sử bản thử cục bộ của Minh

- **Phase 13.** `lobbyChallengeTimed` lưu thời lượng vào lời mời.
  `lobbyCancel` chỉ cho người gửi hủy ID đang còn hiệu lực.
  `lobbyRemovePlayer` thu hồi toàn bộ lời mời liên quan khi rời sảnh hoặc vào trận.
- **Phase 14.** Trong server thử, `tests/lobby_lab.c` tra khóa ngẫu nhiên của tab
  từ header `X-Lab-Key` để xác định người thao tác. Các yêu cầu chạy tuần tự.
  Callback của `lobbyReply` kiểm tra hai người còn rảnh, gọi `gameCreate`,
  gắn cùng trận cho hai phiên và đặt cả hai bận trước khi trả thành công.
  Khi kết thúc, callback nhận điểm tạm và log từ C. Mỗi bên giữ được kết quả
  đến khi tự về sảnh. Chỉ tái sử dụng vùng nhớ trận khi cả hai đã rời.
- **Phase 15.** `client/network.js` gửi lệnh và đọc trọn JSON bằng Fetch.
  `client/lobby.js` cập nhật danh sách mỗi 750 ms, xếp thứ tự yêu cầu, bỏ phản hồi
  của màn hình cũ và ẩn nút cũ khi mất mạng. Bàn cờ hỏi trạng thái mỗi 500 ms.
  Đã nối các điểm chuyển màn hình, màu quân và kết quả trong `app.js`,
  `board.js`, `result.js` trên nhánh Minh. Chế độ chơi với máy vẫn ở `/`.
- **Giới hạn.** Đây là môi trường thử cục bộ dùng HTTP, một yêu cầu mỗi kết nối.
  Trình duyệt xử lý ranh giới phản hồi theo HTTP. C đọc đến hết header và gửi lặp
  cho đủ độ dài. Chưa kiểm chứng đóng khung nhiều lệnh trên socket lâu dài,
  quản lý tài khoản hay truyền file theo giao thức chính thức.

## Đã triển khai

| File                | Nội dung                                                                                                                                                                                                                                            |
| ------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `server/chess.c`    | Bàn đầu, lượt, sinh/kiểm tra/áp dụng nước đi; bảo vệ vua; nhập thành hai phía; bắt tốt qua đường; bốn lựa chọn phong cấp; chiếu hết, hết nước đi nhưng không bị chiếu; một số mẫu thiếu vật chất; hòa 75 nước mỗi bên                               |
| `server/lobby.c`    | Lọc online + đã đăng nhập + chưa chơi; không liệt kê chính mình; giới hạn chênh vị trí hạng ≤10; lời mời có ID/hạn; nhận/từ chối; kiểm tra lại trạng thái và hạng; chặn lời mời trùng/ngược chiều; hủy lời mời liên quan khi tạo trận hoặc rời sảnh |
| `server/chess.h`, `server/lobby.h` | Khai báo luật cờ và sảnh, tách từ header dùng chung ban đầu                                                                                                                                                                     |
| `tests/test_minh.c` | Test luật, số nước perft, sảnh và lời mời; callback giả lập phần tạo trận                                                                                                                                                                           |

`server.h` dùng cả `chess.h` và `lobby.h` cùng các khai báo trận và log.
Đạt đã ghép tài khoản, quản lý phiên và mạng trong bản tích hợp trên `main`.

## Chạy kiểm thử

Xem [README](../README.md#chạy-kiểm-thử) để chạy test C, HTTP và trình duyệt.
Hướng dẫn bàn tự chơi nằm trong [CHESS_LAB.md](CHESS_LAB.md).

## Giao diện ghép với Đạt và Duy

### Luật cờ

- `chessInit` khởi tạo. Mảng 64 ô: a1=0, h1=7, a8=56; dấu chấm là ô rỗng;
  quân trắng viết hoa, quân đen viết thường. Lượt trắng=1, đen=-1.
- `chessParseMove("e2e4", &move)`, phong cấp ví dụ `a7a8n`.
  Chỉ nhận đúng 4/5 ký tự; không tự động phong hậu.
- `chessPlay(&position, move)` trả 1 khi đúng luật và cập nhật cả lượt;
  trả 0 khi sai, giữ nguyên thế cờ. Duy vẫn kiểm tra ID người chơi, đúng lượt
  của phiên và trận còn hoạt động trước khi gọi.
- `chessStatus` xác định trạng thái từ một thế cờ hợp lệ.
  Chiếu hết được ưu tiên trước giới hạn 75 nước.
  `chessPlay` chỉ kiểm tra nước đi; Duy chặn nước tiếp theo khi trận đã kết thúc.
- `chessLegalMoves` trả tổng số nước; chỉ ghi tối đa `capacity` phần tử.
  Dùng `out=NULL, capacity=0` để đếm trước khi cấp chỗ.
- `chessSamePosition` so sánh bàn cờ, lượt, quyền nhập thành và khả năng
  bắt tốt qua đường hợp lệ. Game giữ lịch sử để đếm lặp vị trí.
- Có thể yêu cầu hòa ở lần lặp ba hoặc sau 50 nước mỗi bên không đi tốt,
  không bắt quân. Tự hòa khi lặp năm lần. Cần chốt thêm quy tắc của nhóm
  về nước đi dự kiến và các thế chết phức tạp.
- Tham khảo luật đi và kết quả: [FIDE Laws of Chess](https://handbook.fide.com/chapter/E012023).
  Không tuyên bố bản nền đã bao phủ toàn bộ luật thi đấu FIDE.

### Sảnh

- Đạt chuyển snapshot `LobbyPlayer[]` từ tài khoản/phiên thật; ID là ID phiên
  duy nhất và phải đổi sau mỗi lần đăng nhập, tên là chuỗi có kết thúc NUL,
  hạng là vị trí dương. Thứ hạng bằng điểm vẫn do account.c quyết định.
- `lobbyList` trả tổng số người phù hợp; chỉ ghi tối đa `capacity`.
- Server dùng vòng lặp `select`. `roomAction` gọi `lobbyChallengeTimed` khi gửi,
  với thời gian chờ 60 giây. `lobbyReply` kiểm tra lại người nhận và thứ hạng.
  Callback `createMatch` gọi `gameCreate`, đánh dấu cả hai đang chơi và
  giao quân trắng cho người mời.
- Tạo trận thành công hủy mọi lời mời của cả hai người, ngăn một người vào
  hai trận. Hàm không gửi thông báo; tầng dispatch dùng snapshot lời mời
  để báo nhận/từ chối/hết hạn/hủy cho những client liên quan.
- Gọi `lobbyRemovePlayer` khi logout/disconnect; `lobbyExpire` theo
  thời gian đơn điệu cùng đơn vị với TTL. Bản thử tính đầu hàng khi rời phiên trong ván.
- Lời mời hết hạn dùng slot lại được; ID không được tái sử dụng.
  Server hiện cho 16 phiên và tối đa 128 lời mời.

## Danh sách kiểm tra tích hợp

- [x] Bản nền C biên dịch độc lập, cảnh báo compiler là lỗi.
- [x] Bàn đầu và thế nhập thành khớp số nước perft.
- [x] Vua không được lộ chiếu, vào ô bị tấn công hoặc bị bắt.
- [x] Nhập thành khi đang chiếu/đi xuyên chiếu/vào chiếu bị từ chối.
- [x] Bắt tốt qua đường hết hiệu lực hoặc làm lộ vua bị từ chối.
- [x] Phong cấp đủ hậu, xe, tượng, mã; không bỏ qua lựa chọn.
- [x] Hết nước đi: phân biệt chiếu hết và hòa; kiểm tra 75 nước.
- [x] Giới hạn thách đấu theo 10/11 bậc, không theo chênh điểm.
- [x] Nhận/từ chối/hết hạn; sai người nhận; mời trùng và lời mời đồng thời.
- [x] Kiểm tra lại hạng/sẵn sàng; nhận lại lời mời không tạo trận thứ hai.
- [x] Ghép API qua `server.h`, `chess.h` và `lobby.h`.
- [x] Dùng HTTP qua TCP, C đọc đủ Content-Length và tách các yêu cầu gộp.
- [x] `client/network.js` dùng Fetch để gửi lệnh và nhận JSON.
- [x] client/lobby.js có GUI sảnh và thao tác lời mời bằng dữ liệu mẫu.
- [x] Ghép GUI sảnh với server/lobby.c qua network.js ở chế độ thử hai tab.
- [x] Chuyển thông báo lời mời, danh sách thay đổi, hết hạn/hủy qua socket.
- [x] Ghép callback game.c và chơi bằng hai tab thử.
- [x] Chơi bằng hai tài khoản và kiểm tra người thứ ba thấy sảnh cập nhật.
- [x] Đếm thế lặp và cho yêu cầu hòa trên thế hiện tại.
- [ ] Chốt phạm vi thế chết nâng cao **(còn thiếu)**.
- [ ] Kiểm thử điểm +3/0/-3 đúng một lần và nhận đủ log cùng Đạt/Duy.
- [ ] Thu báo cáo của hai bạn để tổng hợp; quay demo mạng và hoàn thiện báo cáo.

## Kết quả kiểm tra trên Windows

Ngày 16/12/2026, chạy hai vòng hồi quy trên mã client `20caaad` với
`tests/run_review.ps1`. Cả hai vòng đều đạt ở `-O2` và `-O0 -g`.
Bài TCP và Edge trên server chính được chạy riêng với bộ thử phase 27–28.
Hai lượt đầy đủ đều đạt trên cùng máy qua 127.0.0.1.

- `tests/run_minh.ps1` qua 333.364 phép kiểm tra C. Bộ `test_duy.c` cũng đạt khi chạy trong thư mục riêng có `logs/`.
- `tests/test_chess_lab.py` qua 38 bài HTTP, gồm kiểm tra 16 phiên và 8 trận đồng thời.
- `tests/lobby_browser.cjs` qua ba tab Edge, kiểm tra mất kết nối tạm thời,
  hai lời mời cạnh tranh, lượt đi, màu quân, chiếu hết, log giống nhau, tái đấu và đầu hàng.
- `tests/app_browser.cjs` và ba bộ Edge cho bàn tự chơi đều đạt.
- `tests/test_server.py` đã qua các ca TCP gồm yêu cầu cắt/gộp, xác thực,
  16 phiên, khởi động lại, lưu điểm và đổi thứ hạng trong lúc chờ.
- `tests/online_server.py` chạy Edge với server POSIX trên Windows bằng MSYS2.
  Hai bản log tải về khớp từng byte với file của server. Các tài khoản thử
  và log nằm trong thư mục tạm, không ghi vào dữ liệu chơi chính.

## Cách nghiệm thu phase 29 trên LAN (chưa chạy)

1. Trên máy Linux ở mạng thực hành, chạy `make test` rồi mở server với IP LAN
   của máy theo [hướng dẫn](DAT_SERVER.md). Dùng tài khoản thử vì HTTP chưa mã hóa.
2. Dùng hai máy mở cùng địa chỉ và cổng, đăng nhập A và B. Mở thêm phiên C.
   A mời B, B nhận lời. Kiểm tra C không thấy A và B trong danh sách sẵn sàng.
3. Ngắt mạng ngắn ở B rồi nối lại trước 120 giây, kiểm tra bàn đồng bộ và đúng lượt.
   Chơi tới khi kết thúc. So điểm trước và sau đăng nhập lại, kiểm tra C thấy
   hai người khi họ về sảnh. Đổi bên mời để thử ván tiếp.
4. Đối chiếu SHA-256 của hai file tải về và file trong `logs/` bằng `Get-FileHash`
   hoặc `sha256sum`. Ghi mã commit, hệ điều hành, kết quả và ảnh minh chứng.

## Bổ sung bàn tự chơi thử luật

Đã sửa UTF-8/phông chữ và dùng bộ quân PNG của người dùng.
Đã thêm trang HTML/JS tự đi hai bên, gọi trực tiếp luật C qua HTTP server cục bộ trong tests.
Hướng dẫn và phạm vi: [Bàn thử luật C](CHESS_LAB.md).
Trang chưa phải ván trực tuyến với tài khoản, điểm hay log.

## Bổ sung đồng hồ ván và popup

Bàn tự chơi có đồng hồ mặc định 20 phút mỗi bên, chỉnh được trước khi tạo
ván mới. C quản lý thời gian và kết quả: nước sai không dừng giờ, bên hết
giờ trước thua, chiếu hết/hòa dừng hai đồng hồ. Popup hiển thị người thắng
hoặc kết quả hòa. Hoàn tác khôi phục thế cờ và thời gian đầu lượt trước.
API thử luật cũ vẫn giữ; giao diện dùng phiên ván có giờ trong HTTP harness.
Bộ test hiện có 38 bài HTTP và kiểm tra Edge desktop/mobile; chi tiết ở CHESS_LAB.md.
Ván tài khoản có đồng hồ riêng do `server/room.c` quản lý.

## Đầu hàng trong bàn tự chơi

Đã thêm nút đầu hàng cho bên đến lượt, kết thúc sớm dù còn nước/giờ.
C quyết định bên đầu hàng thua, dừng đồng hồ và trả lý do RESIGNED;
GUI hiện popup đối thủ thắng. Yêu cầu lặp hoặc yêu cầu sau kết thúc
không ghi đè kết quả. Đã kiểm thử HTTP và Edge desktop/mobile.

## Phase 12 — kiểm thử và chuẩn bị tích hợp (07/12/2026)

- [x] Sửa test bàn cờ/preview theo ảnh PNG và tên hiển thị hiện tại.
- [x] Kiểm tra 32 ảnh tải thành công ở bàn đầu, preview và mobile.
- [x] Chuẩn hóa ví dụ chạy Windows cho repo/GCC trên ổ F, có lựa chọn GCC trong PATH.
- [x] Soạn [đề xuất API phần Minh](MINH_API_PROPOSAL.md) để Đạt/Duy xem và thống nhất.
- [ ] Đạt/Duy xác nhận giao thức và API chung **(còn thiếu)**.
- [x] Hủy riêng một lời mời và kiểm quyền người gửi, hoàn tất ở phase 13.
- [x] Nối sảnh và lời mời với phiên thật của Đạt tại `/play` ở phase 26–28.
- [x] Ghép nhận lời với gameCreate của Duy, hoàn tất ở phase 14–15 trên máy.

Đề xuất chưa phải giao thức đã chốt. Không đổi server.h hoặc module của Đạt/Duy trong phase này.

Kiểm chứng phase 12: test Edge bàn tự chơi/preview/mobile đã qua; 9 ví dụ JSON hợp lệ và các liên kết tài liệu đã được kiểm tra.
