# Bàn tự chơi và kiểm tra luật C

Trang riêng: http://127.0.0.1:8020/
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

Giữ cửa sổ đó chạy, mở http://127.0.0.1:8020/ trên trình duyệt.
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
- Nhập trực tiếp e2e4 để đi; thử e2e5 ở bàn đầu để kiểm tra từ chối.
- Hoàn tác quay về thế trước, gồm quyền nhập thành và bắt tốt qua đường.
- Đảo bàn chỉ đổi góc nhìn, không thay đổi thế cờ.
- Chơi lại thế này xóa lịch sử và tải lại thế đang chọn.
- Phong cấp: chọn quân trong hộp thoại, hoặc nhập a7a8q/r/b/n.
- Các tab có lịch sử riêng. Tải lại trang đưa về bàn đầu; chưa lưu ván tự động.

| Thế mẫu | Cách thử | Kết quả mong đợi |
| --- | --- | --- |
| Bàn đầu | e2e4, e7e5, g1f3 | Luân phiên lượt, hiện lịch sử |
| Nhập thành | e1g1 rồi e8c8 | Vua và xe cùng đổi ô |
| Bắt tốt qua đường | e5d6 | Tốt đen ở d5 bị lấy khỏi bàn |
| Phong cấp | a7a8, chọn Mã | Có Mã trắng tại a8 |
| Quân bị ghim | e2f2 | Từ chối vì xe rời đi làm lộ vua |
| Chiếu hết trong một nước | g6g7 | Trắng thắng; ván dừng |
| Hết nước nhưng không chiếu | Tải thế | Hòa ngay |
| Giới hạn 75 nước | a1a2 | Hòa sau 150 nửa nước không đi tốt/bắt quân |

Phạm vi còn thiếu giữ đúng như module C: hòa do lặp thế, yêu cầu hòa 50 nước
và mọi thế chết phức tạp chưa được triển khai đầy đủ. Chi tiết hiện ngay
trong mục “Trang này kiểm tra những gì?” trên giao diện.

## Mã nguồn

- client/chess-lab.html, chess-lab.css, chess-lab.js: trang tự chơi.
- client/pieces.js: sáu mẫu SVG tự vẽ, phân biệt Trắng/Đen bằng màu,
  không dùng font quân cờ, emoji hoặc CDN.
- output/chess-desktop-preview.html: đã thêm HTML document/UTF-8,
  font chữ hệ thống hỗ trợ tiếng Việt và nhúng cùng bộ SVG để vẫn mở độc lập.
- tests/chess_lab_server.c: server HTTP cục bộ trên 127.0.0.1, whitelist
  các file giao diện, nối bộ luật C với trình duyệt.
- tests/run_chess_lab.ps1 và .sh: biên dịch/chạy.
- tests/test_chess_lab.py: test HTTP với một C process riêng được tự dừng.
- tests/chess_lab_browser.cjs: test tương tác trên Edge headless.

API thử dùng GET /api/state?scenario=initial&moves=e2e4,e7e5.
Mỗi yêu cầu dựng lại thế từ mẫu và lịch sử, trả bàn cờ, lượt, nước hợp lệ,
số nước đã nhận và trạng thái kết thúc. Một nước sai bị từ chối, giữ nguyên
thế hợp lệ ngay trước đó. Các trang khác không thể làm thay đổi lịch sử
của tab hiện tại.

Đây là HTTP harness riêng cho thử luật, chưa triển khai giao thức
WebSocket của ứng dụng trực tuyến. Socket server của Đạt và quản lý trận
của Duy vẫn giữ nguyên để nhóm tích hợp theo kế hoạch.

## Kết quả kiểm thử

Đã kiểm chứng trên Windows, GCC 13.2.0 và Microsoft Edge:

- Test C hiện có: 333.573 lượt kiểm tra qua.
- 11 bài test tích hợp HTTP qua, gồm UTF-8/tài nguyên, nước sai,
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
