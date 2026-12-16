# Bàn tự chơi và kiểm tra luật C

Trang riêng: http://127.0.0.1:8020/lab
Trang chủ và luồng giao diện: http://127.0.0.1:8020/
Giao diện tổng quan đã sửa: http://127.0.0.1:8020/preview

HTML/CSS/JavaScript hiển thị bàn cờ; chương trình C trong tests gọi trực tiếp
server/chess.c để kiểm tra và áp dụng từng nước. Đây là công cụ thử cục bộ,
không thay thế server chính, tài khoản, tính điểm hoặc ván đấu trực tuyến.

## Chạy trên Windows

Mở PowerShell tại repo:

```powershell
cd F:\laptrinhmang
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\run_chess_lab.ps1 -Compiler F:\msys64\ucrt64\bin\gcc.exe
```

Giữ cửa sổ đó chạy, mở http://127.0.0.1:8020/lab trên trình duyệt.
Ctrl+C dừng server. Nếu cổng đang có phiên bàn thử chạy sẵn, dùng phiên đó,
hoặc thêm tham số -Port 8021 rồi mở URL tương ứng. Đóng phiên chạy trước khi
biên dịch lại cùng file EXE đang được dùng.

Linux/macOS (đã có nhánh code và script, chưa chạy kiểm chứng tại máy Linux):

```sh
sh tests/run_chess_lab.sh
```

## Cách tự kiểm tra

- Chọn quân bên đến lượt, rồi chọn ô đến; chấm tròn gợi ý nước hợp lệ.
- Bạn điều khiển cả hai phía, không có AI.
- Bấm “Đầu hàng” để bên đang đến lượt nhận thua ngay, dù vẫn còn nước hợp lệ và thời gian.
- Nhập trực tiếp e2e4 để đi; thử e2e5 ở bàn đầu để kiểm tra từ chối.
- Hoàn tác quay về thế trước, gồm quyền nhập thành, bắt tốt qua đường và thời gian ở đầu lượt bị hoàn tác.
- Đảo bàn chỉ đổi góc nhìn, không thay đổi thế cờ.
- Chơi lại xóa lịch sử và tải lại thế đang chọn.
- Phong cấp: chọn quân trong hộp thoại, hoặc nhập a7a8q/r/b/n.
- Các tab có lịch sử riêng. Tải lại trang đưa về bàn đầu; chưa lưu ván tự động.

| Thế mẫu                    | Cách thử         | Kết quả mong đợi                           |
| -------------------------- | ---------------- | ------------------------------------------ |
| Bàn đầu                    | e2e4, e7e5, g1f3 | Luân phiên lượt, hiện lịch sử              |
| Nhập thành                 | e1g1 rồi e8c8    | Vua và xe cùng đổi ô                       |
| Bắt tốt qua đường          | e5d6             | Tốt đen ở d5 bị lấy khỏi bàn               |
| Phong cấp                  | a7a8, chọn Mã    | Có Mã trắng tại a8                         |
| Quân bị ghim               | e2f2             | Từ chối vì xe rời đi làm lộ vua            |
| Chiếu hết trong một nước   | g6g7             | Trắng thắng; ván dừng                      |
| Hết nước nhưng không chiếu | Tải thế          | Hòa ngay                                   |
| Giới hạn 75 nước           | a1a2             | Hòa sau 150 nửa nước không đi tốt/bắt quân |

Từ bàn đầu, lặp `g1f3 g8f6 f3g1 f6g8` hai vòng. Bấm **Yêu cầu hòa**
ở lần xuất hiện thứ ba, hoặc tiếp tục đến lần thứ năm để tự hòa.
Nút cũng xuất hiện nếu đã có 100 lượt đi đơn liên tiếp không đi tốt hay bắt quân.
Thử nhanh bằng thế “Giới hạn 75 nước” trước khi đi `a1a2`.

Bản thử tham khảo [Điều 9 của FIDE](https://handbook.fide.com/chapter/E012023).
C chỉ xét yêu cầu ở thế hiện tại. Chưa áp dụng yêu cầu trước nước dự kiến,
quy trình trọng tài hoặc nhận diện tất cả thế chết phức tạp.

## Mã nguồn

- client/chess-lab.html, chess-lab.css, chess-lab.js: trang tự chơi.
- client/pieces.js: dùng 12 ảnh PNG do người dùng cung cấp trong
  res/pieces/white và res/pieces/black, không phụ thuộc font quân cờ hoặc CDN.
- output/chess-desktop-preview.html: đã thêm HTML document/UTF-8,
  font chữ hệ thống hỗ trợ tiếng Việt và nạp cùng bộ PNG qua client/pieces.js;
  có thể mở trực tiếp file HTML trong repo.
- tests/chess_lab_server.c: server HTTP cục bộ trên 127.0.0.1, whitelist
  các file giao diện, nối bộ luật C với trình duyệt.
- tests/run_chess_lab.ps1 và .sh: biên dịch/chạy.
- tests/test_chess_lab.py: test HTTP với một C process riêng được tự dừng.
- tests/chess_lab_browser.cjs: test tương tác trên Edge headless.

API thử luật cũ GET /api/state?scenario=initial&moves=e2e4,e7e5 vẫn được giữ
cho kiểm thử không trạng thái. Trang tự chơi chuyển sang API phiên ván có giờ:

- POST /api/game/start?scenario=initial&durationMs=1200000 tạo ván.
- GET /api/game?id=ID lấy thế cờ, giờ còn lại và kết quả.
- POST /api/game/move?id=ID&move=e2e4 gửi nước đi.
- POST /api/game/claim?id=ID yêu cầu hòa khi có quyền.
- POST /api/game/undo?id=ID hoàn tác nước đi và thời gian đầu lượt.
- POST /api/game/resign?id=ID xử thua bên đến lượt và kết thúc sớm.
- start có thể nhận replace=ID để thay ván cũ của cùng tab.

C giữ thế cờ, lịch sử và cả hai đồng hồ trong RAM. Mỗi tab có một ID ván
riêng; không lưu qua tải lại trang hay khởi động lại server. Harness giới
hạn 64 phiên; nếu đầy có thể tái dùng phiên đã kết thúc. Đây là endpoint
cục bộ không có xác thực, chưa dùng để tổ chức ván trực tuyến.

Đây là HTTP harness riêng cho thử luật, chưa triển khai giao thức
WebSocket của ứng dụng trực tuyến. Socket server của Đạt và quản lý trận
của Duy vẫn giữ nguyên để nhóm tích hợp theo kế hoạch.

## Kết quả kiểm thử

Đã kiểm chứng trên Windows, GCC 13.2.0 và Microsoft Edge:

- Test C hiện có: 333.364 lượt kiểm tra luật cờ và sảnh qua.
- 37 bài test tích hợp HTTP, gồm sảnh nhiều phiên, tài nguyên giao diện chính, ảnh quân PNG, thời gian/kết quả, phiên ván, UTF-8/tài nguyên, nước sai,
  các nước đặc biệt, kết thúc và header HTTP nhận thiếu.
- Test trình duyệt qua: bấm đi quân, gợi ý, hoàn tác/reset/đảo bàn,
  từ chối nước sai, nhập thành, bắt tốt qua đường, hộp chọn phong cấp,
  chiếu hết/hòa; ảnh desktop 1365px và mobile 390px đã được kiểm tra.
- JS syntax check qua. File build/ảnh QA được Git bỏ qua.

Chạy test tích hợp (server EXE cần được biên dịch trước):

```powershell
F:\msys64\ucrt64\bin\python.exe tests/test_chess_lab.py
```

Chạy test trình duyệt tùy chọn, khi bàn thử đang chạy:

```powershell
npm install --prefix build/browser-qa playwright-core --ignore-scripts --no-audit --no-fund
node tests/chess_lab_browser.cjs
```

Runtime của bàn thử chỉ cần EXE C và trình duyệt. Python/Node ở các lệnh
kiểm thử không phải backend của ứng dụng.

Lưu ý kiểm tra tĩnh: GCC analyzer báo fd-leak tại nhánh so sánh SOCKET với
INVALID_SOCKET trên Windows. Trace này được xem là giới hạn cần kiểm tra
của mô hình fd khi phân tích Winsock, chưa dùng để kết luận tài nguyên
socket đã được kiểm chứng. Các đường thoát của harness đã đóng socket
được tạo và cân bằng WSACleanup sau khi khởi tạo thành công.

## Đồng hồ và popup kết quả

- Mặc định 20 phút cho mỗi bên. Đồng hồ của bên đến lượt bắt đầu khi ván
  được tạo; không đợi nước đầu tiên.
- Trong “Ván mới”, đổi “Phút mỗi bên” rồi bấm “Bắt đầu”.
  Chấp nhận 0.1–180 phút, bước 0.1; 0.1 phút = 6 giây để thử hết giờ nhanh.
- Chỉ đồng hồ bên đến lượt chạy. C chuyển lượt và chuyển đồng hồ sau
  một nước hợp lệ; nước sai không đổi lượt và không hoàn lại thời gian.
- Chọn quân phong cấp, đổi góc nhìn, đóng popup và chuyển tab không tạm
  dừng đồng hồ. C dùng GetTickCount64 trên Windows / CLOCK_MONOTONIC trên POSIX;
  JavaScript nội suy số hiển thị và hỏi lại trạng thái server.
- Bên đang đi hết giờ bị xử thua theo yêu cầu. C giữ kết quả và từ chối nước
  đi đến sau hạn; quy tắc này áp dụng trực tiếp cho bản thử, chưa thêm
  ngoại lệ về khả năng chiếu hết của đối thủ khi hết giờ.
- Chiếu hết, hòa hoặc hết giờ dừng cả hai đồng hồ và mở popup kết quả.
  Popup có “Xem bàn cờ” và “Ván mới”; đóng popup không mở lại liên tục.
- Hoàn tác của bàn thử khôi phục hai đồng hồ ở đầu lượt bị hoàn tác,
  bỏ kết quả kết thúc nếu thế trước đó còn chơi được. Đây là công cụ
  thực hành, không phải chính sách hoàn tác cho thi đấu trực tuyến.
- Đổi thế mẫu hoặc “Chơi lại” tạo ván mới với thời lượng đang áp dụng.
  Thay số trong ô thiết lập chỉ có hiệu lực sau khi bấm “Bắt đầu”.

Kiểm thử đồng hồ qua Edge, dùng hạn thật 6 giây, không sửa giả đồng hồ:

```powershell
node tests/chess_lab_clock_browser.cjs
```

Đã kiểm cả hai bên hết giờ, hết giờ khi đang phong cấp, popup thắng/hoà,
nút ván mới, hoàn tác rồi chiếu hết lại cùng thế, chỉnh thời lượng và bố cục desktop/mobile.

## Đầu hàng để kết thúc sớm

Nút “Đầu hàng” nằm dưới bàn cờ. Bên đang đến lượt là bên đầu hàng;
C ghi nhận đối thủ thắng với lý do RESIGNED, giữ nguyên thế cờ và dừng
cả hai đồng hồ. Popup nêu rõ bên đầu hàng và người thắng.

Nút bị vô hiệu sau khi ván kết thúc. Gửi lại yêu cầu đầu hàng hoặc gửi
nước đi sau đó không đổi kết quả. Nếu thời gian đã hết lúc C nhận yêu cầu,
kết quả TIMEOUT được giữ; chiếu hết/hòa đã có cũng không bị ghi đè.

Có thể chọn “Ván mới” để chơi tiếp. Hoàn tác của bàn thử vẫn quay lại
nước đi trước nếu có; đầu hàng trước nước đầu thì dùng “Ván mới”.
Bàn thử chưa tính điểm tài khoản.

Kiểm thử giao diện đầu hàng:

```powershell
node tests/chess_lab_resign_browser.cjs
```

Đã kiểm hai phía đầu hàng khi vẫn còn nước và giờ, đồng hồ dừng,
popup đúng người thắng, trạng thái kết thúc không bị đổi, hoàn tác/ván
mới và bố cục mobile.
