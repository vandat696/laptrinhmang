# Phần việc Đặng Hoàng Minh

Cập nhật ngày 02/12/2026 trên nhánh local `minh_work`. Repo: `F:\laptrinhmang`.
Theo [phân công](TEAM_PLAN.md), Minh phụ trách mạng client, danh sách sẵn sàng,
thách đấu, luật cờ và giao diện sảnh; nhóm tiêu chí chính tương ứng khoảng 7/20 điểm.
Đây là bản nền C độc lập đã viết trước khi chốt frontend, chưa phải ứng dụng hoàn chỉnh. Ngày 02/12/2026 người dùng xác nhận server C, giao diện HTML/JavaScript; phần tiếp theo của client chuyển sang JavaScript.

## Đã triển khai

| File | Nội dung |
| --- | --- |
| `server/chess.c` | Bàn đầu, lượt, sinh/kiểm tra/áp dụng nước đi; bảo vệ vua; nhập thành hai phía; bắt tốt qua đường; bốn lựa chọn phong cấp; chiếu hết, hết nước đi nhưng không bị chiếu; một số mẫu thiếu vật chất; hòa 75 nước mỗi bên |
| `server/lobby.c` | Lọc online + đã đăng nhập + chưa chơi; không liệt kê chính mình; giới hạn chênh vị trí hạng ≤10; lời mời có ID/hạn; nhận/từ chối; kiểm tra lại trạng thái và hạng; chặn lời mời trùng/ngược chiều; hủy lời mời liên quan khi tạo trận hoặc rời sảnh |
| `server/minh.h` | API đề xuất riêng cho hai module, để kiểm thử mà chưa sửa header do Đạt quản lý |
| `client/network.c/.h` | Bản thử TCP độc lập: tách frame, gửi thiếu, giới hạn và EOF; giữ để tham khảo/test, không phải phần kết nối của client trình duyệt |
| `tests/test_minh.c` | Test luật, số nước perft, sảnh, lời mời và framing; callback giả lập phần game/socket |

Không sửa `server.h`, tài khoản, mạng server, quản lý trận hoặc log của hai bạn.
Header `minh.h` là khai báo tạm để chạy độc lập; Đạt có thể tổng hợp vào
`server.h` khi nhóm thống nhất kiểu dữ liệu. Không thêm tầng xử lý trung gian.

## Chạy kiểm thử

Windows PowerShell, có GCC trong PATH:

```powershell
cd F:\laptrinhmang
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\run_minh.ps1
```

Nếu GCC không có trong PATH nhưng dùng bộ MSYS2 hiện có trên máy:

```powershell
.\tests\run_minh.ps1 -Compiler F:\msys64\ucrt64\bin\gcc.exe
```

Linux/macOS với compiler C11 (script được chuẩn bị, chưa kiểm tra trên máy Linux):

```sh
sh tests/run_minh.sh
```

Tất cả file biên dịch nằm trong `build/` và bị loại khỏi Git.
Script bật `-Wall -Wextra -Wpedantic -Werror`.
Các số perft được kiểm: bàn đầu độ sâu 3 = 8.902, độ sâu 4 = 197.281;
Kiwipete độ sâu 1/2/3 = 48/2.039/97.862; thế tàn cuộc xe/tốt độ sâu 3 = 2.812.

## Giao diện ghép với Đạt và Duy

### Luật cờ

- `chess_init` khởi tạo. Mảng 64 ô: a1=0, h1=7, a8=56; dấu chấm là ô rỗng;
  quân trắng viết hoa, quân đen viết thường. Lượt trắng=1, đen=-1.
- `chess_parse_move("e2e4", &move)`, phong cấp ví dụ `a7a8n`.
  Chỉ nhận đúng 4/5 ký tự; không tự động phong hậu.
- `chess_play(&position, move)` trả 1 khi đúng luật và cập nhật cả lượt;
  trả 0 khi sai, giữ nguyên thế cờ. Duy vẫn kiểm tra ID người chơi, đúng lượt
  của phiên và trận còn hoạt động trước khi gọi.
- `chess_status` xác định trạng thái từ một thế cờ hợp lệ.
  Chiếu hết được ưu tiên trước giới hạn 75 nước.
  `chess_play` chỉ kiểm tra nước đi; Duy chặn nước tiếp theo khi trận đã kết thúc.
- `chess_legal_moves` trả tổng số nước; chỉ ghi tối đa `capacity` phần tử.
  Dùng `out=NULL, capacity=0` để đếm trước khi cấp chỗ.
- `chess_same_position` so sánh bàn cờ, lượt, quyền nhập thành và khả năng
  bắt tốt qua đường hợp lệ. Game giữ lịch sử để đếm lặp vị trí.
- Chưa tự xử lý yêu cầu hòa 50 nước, lặp 3/5 lần hoặc mọi thế chết phức tạp
  (ví dụ khóa tốt). Bộ đếm `halfmove` và hàm so sánh đã có để tích hợp.
  Hòa 50 nước là yêu cầu của người chơi, không tự xử hòa ngay ở 100 nửa nước.
  Phạm vi cuối cùng vẫn cần nhóm thống nhất.
- Tham khảo luật đi và kết quả: [FIDE Laws of Chess](https://handbook.fide.com/chapter/E012023).
  Không tuyên bố bản nền đã bao phủ toàn bộ luật thi đấu FIDE.

### Sảnh

- Đạt chuyển snapshot `LobbyPlayer[]` từ tài khoản/phiên thật; ID là ID phiên
  duy nhất và phải đổi sau mỗi lần đăng nhập, tên là chuỗi có kết thúc NUL,
  hạng là vị trí dương. Thứ hạng bằng điểm vẫn do account.c quyết định.
- `lobby_list` trả tổng số người phù hợp; chỉ ghi tối đa `capacity`.
- Mọi thao tác lobby và callback tạo trận chạy trên cùng vòng lặp hoặc
  được bảo vệ bởi cùng mutex nếu nhóm chọn pthread.
- Gửi lời mời: `lobby_challenge`; chuyển đúng ID/hạn cho hai bên qua
  hàm gửi của Đạt. Hạn là tham số, không cố định chính sách 60 giây.
- Nhận/từ chối: `lobby_reply`. Khi nhận lời hợp lệ, module gọi callback
  `LobbyCreateGame(context, challenger, recipient)` của Duy.
  Callback phải kiểm tra lại, tạo đúng một trận, đặt `in_game` cho cả hai
  trước khi trả 1; trả 0 phải giữ nguyên trạng thái.
  Bản đề xuất để người mời cầm trắng, cần nhóm thống nhất trước khi ghép.
- Tạo trận thành công hủy mọi lời mời của cả hai người, ngăn một người vào
  hai trận. Hàm không gửi thông báo; tầng dispatch dùng snapshot lời mời
  để báo nhận/từ chối/hết hạn/hủy cho những client liên quan.
- Gọi `lobby_remove_player` khi logout/disconnect; `lobby_expire` theo
  thời gian đơn điệu cùng đơn vị với TTL. Chưa tự xử thua do disconnect.
- Lời mời hết hạn dùng slot lại được; ID không được tái sử dụng.
  Có giới hạn 128 người và 128 lời mời, báo lỗi khi đầy.

### Bản thử truyền dòng TCP bằng C (trước khi chốt frontend)

Đề xuất độc lập: `[4 byte độ dài big-endian][payload 1..16384 byte]`.
Đây là lựa chọn để kiểm thử; chưa phải giao thức đã được nhóm chốt.
Duy vẫn là người tổng hợp đặc tả giao thức chính thức.

- Mỗi kết nối có một `NetworkReader` và `NetworkWriter`, init khi bắt đầu.
- Một nơi duy nhất gọi recv; chuyển số byte thực nhận vào `network_feed`.
  Callback nhận đúng từng payload, độ dài tường minh, không giả định chuỗi C.
  Con trỏ payload chỉ sống trong callback; sao chép nếu cần lưu.
- Không gọi đệ quy feed/reset từ callback; API dùng trên một thread/vòng lặp.
- `network_queue` xếp frame; `network_flush` gọi adapter send và giữ phần
  chưa gửi. Khi hàng đợi đầy, đợi gửi bớt rồi thử lại, không bỏ thông điệp.
- Adapter send trả số byte gửi được; `NETWORK_SEND_AGAIN` khi would-block,
  0 khi đóng, -1 khi lỗi. Adapter xử lý EINTR và lỗi tương ứng hệ điều hành.
- Khi recv=0, gọi `network_finish` để phát hiện frame chưa nhận đủ.
  Frame sai/gửi lỗi: đóng kết nối, init lại cho kết nối mới.
- Payload log có thể chứa byte 0; file lớn cần chia chunk có ID, offset,
  tổng độ dài theo đặc tả của Duy. Module chưa nhận/lưu file log hoàn chỉnh.
- Chưa gọi socket/connect/select thật, chưa mã hóa lệnh tài khoản/sảnh,
  chưa có GUI. Những phần này chờ nền tảng và giao thức chung, tránh
  tự chọn công nghệ cho cả nhóm.

## Danh sách kiểm tra trước tích hợp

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
- [x] Nhận thiếu/gộp header/payload; gửi thiếu; byte 0; giới hạn; EOF.
- [ ] Chốt và tổng hợp API vào server.h với Đạt.
- [ ] Chốt môi trường, định dạng lệnh và framing với cả nhóm.
- [ ] client/network.js kết nối WebSocket theo đề xuất, xử lý message/lỗi/đóng và phân phối sự kiện.
- [ ] client/lobby.js dựng GUI sảnh HTML/CSS, hiển thị dữ liệu và gửi lựa chọn qua network.js.
- [ ] Chuyển thông báo lời mời, danh sách thay đổi, hết hạn/hủy qua socket.
- [ ] Ghép callback game.c và chơi bằng hai client đăng nhập thật.
- [ ] Chốt/tích hợp hòa theo lịch sử, hòa theo yêu cầu và thế chết còn thiếu.
- [ ] Kiểm thử điểm +3/0/-3 đúng một lần và nhận đủ log cùng Đạt/Duy.
- [ ] Thu báo cáo của hai bạn để tổng hợp; quay demo mạng và hoàn thiện báo cáo.

Các mục liên quan tài khoản, socket server, điểm, log và GUI hiện chưa
được kiểm chứng bằng sản phẩm tích hợp; test dùng callback giả không
thay thế bài demo hai client/server thật.

## Kết quả kiểm tra trên máy hiện tại

Bộ test C11 với GCC 13.2.0 (MSYS2 UCRT64, Windows) đã chạy qua.
GCC static analyzer (`-fanalyzer`) kiểm tra ba module không báo lỗi.
Kiểm tra UndefinedBehaviorSanitizer chưa chạy được vì bộ GCC hiện tại thiếu
thư viện `libubsan` (linker báo `cannot find -lubsan`); không tính đây là
một lần kiểm thử sanitizer thành công. Chưa kiểm chứng trên Linux hoặc qua socket thật.

## Commit theo phase

1. `phase-1: luat-co-vua`
2. `phase-2: sanh-va-thach-dau`
3. `phase-3: truyen-dong-client`
4. `phase-4: kiem-thu-C-doc-lap`
5. `phase-5: tai-lieu-ban-giao-Minh`
6. `phase-6: chot-server-C-va-giao-dien-web`
7. `phase-7: sua-font-va-quan-co-SVG`
8. `phase-8: ban-tu-choi-kiem-tra-luat-C`
9. `phase-9: dong-ho-van-co-va-popup-ket-qua`
10. `phase-10: dau-hang-va-ket-thuc-van-som`
11. `phase-11: readme-huong-dan-chay-va-push-git`

## Kế hoạch tiếp theo với frontend HTML/JavaScript

Đã chốt: server C, frontend HTML/JavaScript. Đề xuất đường truyền:
HTML/CSS/JS trên trình duyệt ↔ WebSocket ↔ server C.
WebSocket và schema thông điệp vẫn cần nhóm thống nhất; chưa có mã triển khai.

1. Chuẩn bị ví dụ thông điệp sảnh, lời mời, tạo trận và mã lỗi; phối hợp Đạt/Duy chốt API và giao thức. Đề xuất một JSON message cho mỗi sự kiện.
2. Làm server thử bằng C riêng trong tests, đủ HTTP/WebSocket để kiểm tra kết nối, gửi/nhận và đóng với trình duyệt. Ghi rõ dữ liệu phiên/trận giả lập trong tài liệu demo.
3. Viết client/network.js: một kết nối, một nơi nhận message, phân phối theo loại; hiển thị lỗi và xử lý đóng. Browser API lo WebSocket framing; server C vẫn phải xử lý TCP và WebSocket đúng quy tắc.
4. Viết client/lobby.js: nhận danh sách, gửi lời mời, nhận/từ chối, hiển thị hết hạn/hủy; nối với server/lobby.c qua giao thức.
5. Demo hai tab trình duyệt với server thử: dữ liệu phiên giả lập, danh sách thật qua mạng, lời mời và xác nhận tạo trận giả lập; chưa tính là chơi được ván cờ.
6. Ghép phiên/tài khoản của Đạt và tạo trận của Duy; Duy nối board.js/result.js, gọi luật từ chess.c.
7. Hoàn thiện luật còn thiếu theo phạm vi chốt, kiểm thử ván thật/kết quả/log/chơi tiếp và báo cáo.

server/network.c thuộc Đạt xử lý HTTP/WebSocket thật; Minh dùng server thử để phát triển trước.
Minh tiếp tục sở hữu server/chess.c và server/lobby.c. JavaScript gửi thao tác và hiển thị kết quả server xác nhận.
Bản HTML trong output giữ vai trò mẫu bố cục, chưa phải ứng dụng chơi cờ.

## Bổ sung bàn tự chơi thử luật

Đã sửa UTF-8/phông chữ và thay quân bằng SVG.
Đã thêm trang HTML/JS tự đi hai bên, gọi trực tiếp luật C qua HTTP server cục bộ trong tests.
Hướng dẫn và phạm vi: [Bàn thử luật C](CHESS_LAB.md).
Trang chưa phải ván trực tuyến với tài khoản, điểm hay log.


## Bổ sung đồng hồ ván và popup

Bàn tự chơi có đồng hồ mặc định 20 phút mỗi bên, chỉnh được trước khi tạo
ván mới. C quản lý thời gian và kết quả: nước sai không dừng giờ, bên hết
giờ trước thua, chiếu hết/hòa dừng hai đồng hồ. Popup hiển thị người thắng
hoặc kết quả hòa. Hoàn tác khôi phục thế cờ và thời gian đầu lượt trước.
API thử luật cũ vẫn giữ; giao diện dùng phiên ván có giờ trong HTTP harness.
Đã qua 23 bài test HTTP và test Edge desktop/mobile; chi tiết ở CHESS_LAB.md.
Phần này hiện phục vụ bàn tự chơi, chưa ghép vào game.c của hệ thống trực tuyến.


## Đầu hàng trong bàn tự chơi

Đã thêm nút đầu hàng cho bên đến lượt, kết thúc sớm dù còn nước/giờ.
C quyết định bên đầu hàng thua, dừng đồng hồ và trả lý do RESIGNED;
GUI hiện popup đối thủ thắng. Yêu cầu lặp hoặc yêu cầu sau kết thúc
không ghi đè kết quả. Đã kiểm thử HTTP và Edge desktop/mobile.
