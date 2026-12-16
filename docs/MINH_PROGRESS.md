# Phần việc Đặng Hoàng Minh

Tình trạng mã nguồn trên nhánh `minh_work` sau khi loại bỏ thử nghiệm TCP cũ.
Theo [phân công](TEAM_PLAN.md), Minh phụ trách mạng client, danh sách sẵn sàng,
thách đấu, luật cờ và giao diện sảnh; nhóm tiêu chí chính tương ứng khoảng 7/20 điểm.

## Đối chiếu ngày 16/12/2026

Bản mới nhất nằm ở [đánh giá phase 24](MINH_REVIEW_PHASE_24.md).
Báo cáo [phase 17](MINH_QA_PHASE_17.md) ghi nhận lỗi ở phiên bản cũ.

Đã ghép `origin/duy-match` tại `5550141` vào `minh_work`. Các hàm của Duy trong
`game.c` và `log.c` đã chạy cùng sảnh và luật của Minh. Xem
[hướng dẫn chạy hai tab](../README.md#thử-hai-người-trên-cùng-máy-tại-lobby).

| Bước | Đầu việc của Minh                          | Kết quả và điều kiện còn lại                                                                                                                       |
| ---- | ------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1    | Kết nối và nhận dữ liệu trong `network.js` | Đã gửi và đọc JSON qua HTTP. Máy chủ chung, phiên tin cậy và giao thức của nhóm **(còn thiếu)**                                                    |
| 2    | Lọc danh sách sẵn sàng                     | Đã loại chính mình, người vắng mặt, chưa xác thực hoặc đang chơi. Cần thay phiên và hạng thử bằng dữ liệu của Đạt **(còn thiếu)**                  |
| 3    | Thách đấu và giới hạn 10 bậc               | Đã kiểm tra tại C cả lúc gửi lẫn nhận. Đúng 10 được phép, 11 bị chặn. Hạng thử tính theo điểm các phiên online                                     |
| 4    | Nhận, từ chối, hủy, hết hạn                | Đã kiểm quyền theo ID phiên, hủy riêng theo ID lời mời và thu hồi lời mời cạnh tranh                                                               |
| 5    | Chuyển vào cùng trận                       | Đã gọi `game_create` của Duy, hai tab cùng ID trận, chơi được hai màu, về sảnh và tái đấu                                                          |
| 6    | Luật và kết quả                            | Đã thử perft, nước đặc biệt, chiếu hết và các loại hòa nêu dưới. Đã có hòa lặp thế và yêu cầu hòa. Thế chết phức tạp **(còn thiếu)**               |
| 7    | Kiểm thử và báo cáo                        | Có kết quả C, HTTP, Edge và tóm tắt kỹ thuật bên dưới. Báo cáo của hai thành viên, chạy trên máy demo và nghiệm thu đủ 13 tiêu chí **(còn thiếu)** |

### Báo cáo kỹ thuật phần Minh

- **Phase 13.** `lobby_challenge_timed` lưu thời lượng vào lời mời.
  `lobby_cancel` chỉ cho người gửi hủy ID đang còn hiệu lực.
  `lobby_remove_player` thu hồi toàn bộ lời mời liên quan khi rời sảnh hoặc vào trận.
- **Phase 14.** Trong server thử, `tests/lobby_lab.c` tra khóa ngẫu nhiên của tab
  từ header `X-Lab-Key` để xác định người thao tác. Các yêu cầu chạy tuần tự.
  Callback của `lobby_reply` kiểm tra hai người còn rảnh, gọi `game_create`,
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
| `server/minh.h`     | API đề xuất riêng cho hai module, để kiểm thử mà chưa sửa header do Đạt quản lý                                                                                                                                                                     |
| `tests/test_minh.c` | Test luật, số nước perft, sảnh và lời mời; callback giả lập phần tạo trận                                                                                                                                                                           |

Duy đã đưa `#include "minh.h"` vào `server.h` cùng khai báo trận và log.
Các hàm tài khoản, phiên và mạng dùng chung vẫn cần Đạt bổ sung.

## Chạy kiểm thử

Xem [README](../README.md#chạy-kiểm-thử) để chạy test C, HTTP và trình duyệt.
Hướng dẫn bàn tự chơi nằm trong [CHESS_LAB.md](CHESS_LAB.md).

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
- Có thể yêu cầu hòa ở lần lặp ba hoặc sau 50 nước mỗi bên không đi tốt,
  không bắt quân. Tự hòa khi lặp năm lần. Cần chốt thêm quy tắc của nhóm
  về nước đi dự kiến và các thế chết phức tạp.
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
  thời gian đơn điệu cùng đơn vị với TTL. Bản thử tính đầu hàng khi rời phiên trong ván.
- Lời mời hết hạn dùng slot lại được; ID không được tái sử dụng.
  Có giới hạn 128 người và 128 lời mời, báo lỗi khi đầy.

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
- [ ] Chốt và tổng hợp API vào server.h với Đạt.
- [ ] Chốt môi trường, định dạng lệnh và framing với cả nhóm.
- [ ] client/network.js kết nối WebSocket theo đề xuất, xử lý message/lỗi/đóng và phân phối sự kiện.
- [x] client/lobby.js có GUI sảnh và thao tác lời mời bằng dữ liệu mẫu.
- [x] Ghép GUI sảnh với server/lobby.c qua network.js ở chế độ thử hai tab.
- [ ] Chuyển thông báo lời mời, danh sách thay đổi, hết hạn/hủy qua socket.
- [x] Ghép callback game.c và chơi bằng hai tab thử.
- [ ] Chơi bằng hai tài khoản đăng nhập thật **(còn thiếu)**.
- [x] Đếm thế lặp và cho yêu cầu hòa trên thế hiện tại.
- [ ] Chốt phạm vi thế chết nâng cao **(còn thiếu)**.
- [ ] Kiểm thử điểm +3/0/-3 đúng một lần và nhận đủ log cùng Đạt/Duy.
- [ ] Thu báo cáo của hai bạn để tổng hợp; quay demo mạng và hoàn thiện báo cáo.

## Kết quả kiểm tra trên Windows

- `tests/run_minh.ps1` qua 333.364 phép kiểm tra C. Bộ `test_duy.c` cũng đạt khi chạy trong thư mục riêng có `logs/`.
- `tests/test_chess_lab.py` qua 37 bài HTTP, gồm kiểm tra 16 phiên và 8 trận đồng thời.
- `tests/lobby_browser.cjs` qua ba tab Edge, kiểm tra mất kết nối tạm thời,
  hai lời mời cạnh tranh, lượt đi, màu quân, chiếu hết, log giống nhau, tái đấu và đầu hàng.
- `tests/app_browser.cjs` và ba bộ Edge cho bàn tự chơi đều đạt.
- Chưa kiểm chứng trên Linux hoặc server chính của nhóm.

## Thứ tự ghép vào server chính

1. Đạt cung cấp cách tra phiên, lấy hạng, gửi và nhận thông điệp. Nhóm chốt
   giao thức và cách xử lý mất kết nối với Duy. Xem [đề xuất API](MINH_API_PROPOSAL.md).
2. Minh nối `network.js` vào giao thức đó và thay nguồn người chơi thử bằng dữ liệu thật.
   Giữ quy trình kiểm tra và tạo trận đã thử. Duy ghép chuyển nước đi và log trên cùng kết nối.
3. Chạy lại với ba phiên đăng nhập, kiểm tra nhận thiếu/gộp, mất mạng, cộng điểm
   một lần, nhận đủ log ở hai phía và tái đấu. Tổng hợp minh chứng cùng hai bạn.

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
Bộ test hiện có 37 bài HTTP và kiểm tra Edge desktop/mobile; chi tiết ở CHESS_LAB.md.
Phần này hiện phục vụ bàn tự chơi, chưa ghép vào game.c của hệ thống trực tuyến.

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
- [ ] Nối sảnh và lời mời qua mạng thật; cần socket/phiên/thứ hạng của Đạt **(còn thiếu)**.
- [x] Ghép nhận lời với game_create của Duy, hoàn tất ở phase 14–15 trên máy.

Đề xuất chưa phải giao thức đã chốt. Không đổi server.h hoặc module của Đạt/Duy trong phase này.

Kiểm chứng phase 12: test Edge bàn tự chơi/preview/mobile đã qua; 9 ví dụ JSON hợp lệ và các liên kết tài liệu đã được kiểm tra.
