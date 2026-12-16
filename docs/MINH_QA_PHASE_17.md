# Kiểm thử toàn bộ dự án cờ vua · 16/12/2026

**Nhánh `minh_work`, phiên bản kiểm tra `81b6add`.** Đã chạy hai vòng trên Windows trong bản sao tạo bằng `git archive`, không dùng phiên chơi của người dùng. Đây là báo cáo kiểm tra. Các lỗi bên dưới vẫn còn trong phiên bản này.

**Kết luận.** Có thể demo hai người trên `/lobby` với server thử. Chưa đủ điều kiện nghiệm thu toàn bộ 13 tiêu chí. Chạy chương trình chính biên dịch từ `server/*.c` chỉ in thông báo rồi thoát. Tài khoản, phiên đăng nhập, xếp hạng theo điểm và kết nối lâu dài chưa hoạt động trong server chính.

## 1. Hai vòng kiểm thử độc lập

Mỗi vòng biên dịch lại chương trình chính, bộ kiểm tra của Minh và Duy cùng server thử bằng GCC C11, bật `-Wall -Wextra -Wpedantic -Werror`. Mỗi bộ Edge dùng một trình duyệt mới. Server thử chạy riêng trên cổng 8051 và 8052. Các bài HTTP tự mở cổng tạm.

| Hạng mục                           | Vòng 1 · -O2                        | Vòng 2 · -O0 -g           |
| ---------------------------------- | ----------------------------------- | ------------------------- |
| Kiểm tra cú pháp toàn bộ JS và CJS | Đạt                                 | Đạt                       |
| Server chính                       | Biên dịch được, chưa phục vụ client | Cùng kết quả              |
| `test_minh.c`                      | 333.364 phép kiểm tra đạt           | 333.364 phép kiểm tra đạt |
| `test_duy.c`                       | Đạt                                 | Đạt                       |
| `test_chess_lab.py`                | 29/29, 12,246 giây                  | 29/29, 12,418 giây        |
| `lobby_browser.cjs`                | Đạt                                 | Đạt                       |
| `app_browser.cjs`                  | Đạt                                 | Đạt                       |
| `chess_lab_browser.cjs`            | Đạt                                 | Đạt                       |
| `chess_lab_clock_browser.cjs`      | Đạt                                 | Đạt                       |
| `chess_lab_resign_browser.cjs`     | Đạt                                 | Đạt                       |

Số 333.364 bao gồm các khẳng định khi duyệt cây nước đi (perft). Các ca bổ sung dưới đây nằm ngoài bộ kiểm thử chuẩn. Không dùng tổng số kiểm tra để quy đổi thành điểm.

## 2. Đối chiếu 13 tiêu chí

Nguồn yêu cầu gồm [đề bài và thang điểm](../PROJECT_NOTES.md) cùng [phân công](TEAM_PLAN.md). “Đạt trong bản thử” áp dụng cho HTTP cục bộ trên Windows. Cần nghiệm thu lại trên server chính khi ghép.

| STT | Tiêu chí                   | Kết quả                                                                                    | Điều kiện còn lại                                                               |
| --- | -------------------------- | ------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------- |
| 1   | Xử lý truyền dòng          | Một yêu cầu HTTP mỗi kết nối, nhận được header chia nhỏ                                    | Kiểm tra thông điệp thiếu/gộp và gửi thiếu theo giao thức chính **(còn thiếu)** |
| 2   | Vào/ra socket server       | Server thử xử lý tuần tự, một kết nối có thể làm chậm kết nối khác                         | Cơ chế phục vụ nhiều client của Đạt **(còn thiếu)**                             |
| 3   | Đăng ký, quản lý tài khoản | Giao diện kiểm tra định dạng, chưa lưu người dùng                                          | `server/account.c` **(còn thiếu)**                                              |
| 4   | Đăng nhập và phiên         | `auth.js:29` tạo hồ sơ mẫu. `/lobby` cấp phiên tạm riêng                                   | Xác thực và ràng buộc phiên với tài khoản **(còn thiếu)**                       |
| 5   | Danh sách sẵn sàng         | Đúng ở bản thử, 16 phiên và 8 trận tách biệt, về sảnh lại thấy nhau                        | Dữ liệu online và hạng thật **(còn thiếu)**                                     |
| 6   | Chuyển thách đấu           | Đúng 10 bậc được mời, 11 bị chặn, chặn trùng và mời ngược                                  | Xếp hạng theo điểm và quy tắc đồng hạng **(còn thiếu)**                         |
| 7   | Từ chối, nhận lời          | Đúng quyền, chỉ tạo một trận. Còn lỗi thông báo khi trùng thời điểm                        | Lỗi 5 bên dưới                                                                  |
| 8   | Chuyển nước đi             | Hai phía thấy cùng ván, đúng lượt, từ chối sai lượt                                        | Lỗi 1 khi lịch sử đầy                                                           |
| 9   | Luật nước đi               | Đạt trong phạm vi đã thử gồm nhập thành, bắt tốt qua đường, phong cấp, bảo vệ vua và perft | Chưa có bằng chứng bao phủ mọi thế cờ                                           |
| 10  | Xác định kết quả           | Qua chiếu hết, hết nước, thiếu vật chất cơ bản, hòa 75 nước mỗi bên, hết giờ và đầu hàng   | Lỗi 4 và phạm vi hòa theo lịch sử **(còn thiếu)**                               |
| 11  | Ghi log                    | Có file khi đường dẫn ghi được. Dùng giờ đơn điệu và IP cố định của bản thử                | Lỗi 1, 3 và thời gian thực, IP thật **(còn thiếu)**                             |
| 12  | Chuyển kết quả và log      | Hai file tải về trùng từng byte với file C trong ca thành công                             | Phát hiện ghi/gửi lỗi và kiểm tra khi nhận thiếu **(còn thiếu)**                |
| 13  | Xin ngừng                  | Đầu hàng hợp lệ cập nhật +3/−3 một lần, tái đấu được                                       | Lỗi 2 khi chưa tải được trạng thái đầu tiên                                     |

## 3. Lỗi tái hiện được và thứ tự sửa

### 1. Cao · Ván bị kẹt hoặc mất lịch sử sau 512 lượt đi đơn

- **Thử hai lần qua HTTP và hai cấu hình C.** Lặp cụm `g1f3 g8f6 f3g1 f6g8` 32 lần, xen một nước tốt mỗi bên trên các cột a, b, c, d ở cuối mỗi cụm 128 lượt đi để đặt lại bộ đếm 75 nước. Dùng hành vi hiện tại chưa tự xử hòa lặp thế.
- **Thực tế.** Lượt 513 trả `HISTORY_LIMIT` trong khi `ended=false` và còn 20 nước hợp lệ. Gọi trực tiếp `game_move` thì 520 lượt được chấp nhận nhưng chỉ lưu 512 lượt.
- **Duy và Minh.** `tests/lobby_lab.c:191`, `server/game.c:100–105`. Bảo đảm mỗi nước được chấp nhận đều ghi được vào lịch sử. Kiểm tra dung lượng trước khi đổi bàn cờ, thống nhất xử lý khi hết chỗ. Thử lại cả API lẫn log hai bên.

### 2. Cao · Đã xác nhận rời nhưng vẫn mắc trong ván khi chưa tải được bàn

- **Thử hai lần trên Edge.** B nhận lời, tạm ngắt riêng yêu cầu `/api/room/state` của B trước lần tải đầu. Khi có nút **Thử lại**, bấm **Sảnh** và xác nhận **Rời ván**. Các lệnh sảnh và đầu hàng vẫn có thể kết nối.
- **Thực tế.** B quay về màn hình lỗi tải bàn. A vẫn trong trận. `Board.resign()` trả thành công khi chưa có dữ liệu, không gửi lệnh đầu hàng. C vẫn giữ ván nên thao tác về sảnh bị từ chối.
- **Minh phối hợp Duy.** `client/board.js:363`, `client/app.js:121–130`, `client/network.js` phần `back`. Dùng ID trận đã nhận ở sảnh, chỉ báo rời thành công khi C xác nhận. Cách tạm thời là khôi phục mạng, bấm **Thử lại** rồi đầu hàng.

### 3. Cao · Ghi hoặc chuyển log thất bại nhưng thiếu trạng thái báo lỗi

- **Thử hai cấu hình C.** Chạy từ thư mục không có `logs/`, cho hàm gửi trả lỗi ở cả hai người. Kết thúc ván vẫn trả 1, gọi gửi hai lần, không có file và không lưu kết quả giao nhận. Khi bỏ qua hàm cập nhật điểm, cờ `score_applied` vẫn bằng 1.
- **Duy và Đạt.** `server/game.c:70–85` bỏ qua kết quả của `log_write` và `log_send`. `server/log.c:87` không so số byte thực ghi. Cần tách trạng thái kết thúc ván, cập nhật điểm và giao log cho từng người. Thử gửi lại khi ghi/gửi lỗi, không cộng điểm hai lần.

### 4. Vừa · Mất popup thắng khi đang hỏi xác nhận rời ván

- **Thử hai lần trên Edge.** A mở hộp thoại rời ván. B đầu hàng. A bấm **Tiếp tục chơi**.
- **Thực tế.** A được ghi thắng, bàn hiện ván đã kết thúc nhưng popup không mở. B thấy popup thua. A có thể bấm **Kết quả** thủ công.
- **Đạt phối hợp Duy.** `client/app.js:86,114–120`. Khi ván kết thúc từ phía đối thủ, đóng hộp thoại rời đã hết hiệu lực và hiện kết quả một lần.

### 5. Vừa · Thông báo hết hạn phụ thuộc thứ tự yêu cầu

- **Thử hai cấu hình C bằng mốc thời gian truyền vào hàm.** A mời B. Tại đúng 60.000 ms, nếu lấy danh sách trước, cả hai nhận `EXPIRED`. Nếu C gửi lời mời mới trước, cả A lẫn B không nhận mã hết hạn của lời mời cũ. Lời cũ vẫn bị loại đúng hạn.
- **Minh.** `server/lobby.c:65` dọn lời hết hạn trước khi `tests/lobby_lab.c:169–179` ghi thông báo. Mỗi phiên chỉ có một `notice`, thiếu ID lời mời. Thử hủy lời C rồi gửi lời A trước lần tải kế tiếp cho thấy thông báo hủy cũ vẫn đi kèm lời mới. Cần ghi nhận sự kiện theo ID trước khi thu hồi và kiểm thử cả hai thứ tự.

## 4. Giới hạn cần chốt riêng với nhóm

- **Luật.** Sau bốn chu kỳ đi mã về vị trí đầu, lần xuất hiện thứ năm vẫn cho chơi. Chưa có yêu cầu hòa 50 nước hoặc lặp ba lần, chưa nhận diện mọi thế chết phức tạp. Phạm vi này chưa được nhóm chốt. Bộ đếm 150 lượt đi đơn không đi tốt hoặc ăn quân đã xử hòa và giữ nguyên điểm cho hai bên.
- **Phiên.** Sau 120 giây không có yêu cầu từ tab, C thu hồi phiên khi xử lý yêu cầu tiếp theo. Đã kiểm chứng bằng mốc thời gian mô phỏng. Tab ở trang kết quả cũng có thể mất phiên vì ngừng hỏi trạng thái. Khi một người mất phiên trong ván, đối thủ còn kết nối thắng ở bản thử. Cần chốt chính sách cho phiên thật.
- **Mạng.** Một yêu cầu được gửi thành hai phần cách nhau khoảng 550 ms đã làm yêu cầu danh sách của tab khác chờ 547 ms trong một lần đo. `tests/chess_lab_server.c:650–652` thực hiện nhận, xử lý và đóng lần lượt. Đây là số đo cục bộ, chưa dùng để suy ra sức tải của server chính.
- **Log.** Ví dụ nhận được `START 362784359` và `END 362785218`. Đây là mili giây từ đồng hồ đơn điệu, không xác định được ngày giờ thực. Tiếp tục dùng đồng hồ đơn điệu để tính giờ chơi, lưu riêng thời điểm thực và IP lấy từ kết nối cho log chính thức.
- **API trận.** `game_init` tạo trạng thái được `game_is_active` coi là đang chơi ngay khi chưa gọi `game_create`. Bản thử kiểm tra thêm số người giữ trận. Cần thống nhất trạng thái ô trận trống trước khi ghép server.
- **Điểm và hạng.** Điểm tạm được C tính, hạng ở `tests/lobby_lab.c:100` dựa theo vị trí ô phiên. Đổi điểm chưa đổi hạng. `client/result.js` tự suy ra chênh lệch điểm và có thể tạo log mẫu khi thiếu dữ liệu C. Khi ghép chính thức cần phân biệt log đã nhận đủ với log dựng tại máy.

## 5. Kiểm chứng bổ sung đã đạt

- Hai lượt thử HTTP, mỗi lượt đủ 16 phiên, phiên thứ 17 nhận 503, sau khi rời có thể cấp lại chỗ. Tám trận hoạt động cùng thời điểm trên một server. Đối chiếu ID, người chơi, điểm, nước đi và log từng cặp.
- Hai lượt, mỗi lượt 10 lần gửi đồng thời hai lệnh nhận lời cho cùng một người. Mỗi lần chỉ có một ID trận. Lời còn lại bị thu hồi.
- Đã so log HTTP với file trên ổ đĩa. Hai vòng Edge tải log từ cả hai tab sau đầu hàng, mỗi file 133 byte và giống file C từng byte.
- Đã thử hết giờ phía Đen trước yêu cầu đầu hàng trễ của Trắng, đóng tab giữa ván, từ chối một lời khi còn lời khác, rời sảnh và tái đấu. Đã kiểm mốc 59.999 ms còn hiệu lực và 60.000 ms hết hạn.
- Đã kiểm đồng hồ mặc định 20 phút, thời lượng tùy chỉnh, hết giờ khi phong cấp, popup thắng/hòa, hoàn tác bàn tự chơi, PNG và UTF-8 trên Edge. Các kích thước điện thoại được mô phỏng bằng độ rộng trình duyệt.

## 6. Phạm vi và cách kiểm lại

Lệnh chạy các bộ chuẩn nằm trong [README](../README.md#chạy-kiểm-thử). Chạy kiểm tra Duy trong bản sao riêng vì test ghi vào `logs/match_43.log` và `logs/match_44.log`. Các ca biên trong mục 3 được chạy riêng, chưa có trong 29 bài HTTP chuẩn. Không sửa mã chức năng trong đợt kiểm tra.

Ưu tiên của Minh là xử lý thông báo hết hạn, phối hợp sửa thao tác rời ván, rồi kiểm tra lại với phiên và hạng thật. Duy cần thống nhất giới hạn lịch sử và xử lý ghi/gửi log. Đạt cần hoàn thiện server chính, tài khoản và phiên. Sau khi ghép, chạy lại trên hai máy thật, đối chiếu điểm sau đăng nhập lại và xác nhận log đủ byte khi kết nối gián đoạn. Chưa kiểm tra Linux, môi trường mạng ngoài máy hoặc tài khoản thật.
