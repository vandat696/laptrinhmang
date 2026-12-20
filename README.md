# Cờ vua — server C, giao diện HTML/JavaScript

Tên hàm do nhóm viết dùng `camelCase`, ví dụ `serverRun()`, `chessPlay()` và
`gameCreate()`. Tên hàm thư viện giữ theo API của thư viện. Kiểu dữ liệu dùng
`PascalCase`, hằng số và macro dùng `UPPER_SNAKE_CASE`.

Repository: https://github.com/vandat696/laptrinhmang

Xem [bảng đối chiếu 13 tiêu chí và kết quả kiểm thử ngày 17/12](docs/ACCEPTANCE_2026_12_17.md).

## Chơi trực tuyến bằng tài khoản thật

Server chính chạy trên Linux hoặc WSL với GCC, Make và libcrypt (libxcrypt).
Trên Ubuntu cần `build-essential`, `libcrypt-dev` và `python3` để chạy kiểm thử.
Trong PowerShell tại thư mục gốc của dự án, chạy

```powershell
wsl --exec make run
```

Mở [trang chơi](http://127.0.0.1:8080/) ở hai tab, đăng ký hai tên khác nhau.
Tại sảnh, một bên nhấn **Thách đấu**, bên kia nhấn **Nhận lời**. Mỗi bên có 5 phút.
Để thử nhanh, đi e2–e4 rồi cho bên đen đầu hàng. Cả hai có thể tải log ở trang
kết quả. Đăng xuất và đăng nhập lại để kiểm tra điểm. Dừng server bằng Ctrl+C.

Trong Linux, dùng `make run` để chạy hoặc `make test` để kiểm tra bằng dữ liệu
tách riêng. Từ PowerShell dùng `wsl --exec make test`.
Xem [báo cáo phần Đạt](docs/DAT_SERVER.md) để giải thích socket, bộ đệm, phiên,
xếp hạng và cách chạy trên mạng LAN. Server dùng HTTP chưa mã hóa, chỉ dùng
tài khoản thử và mạng tin cậy.

<<<<<<< HEAD
### Chơi từ máy khác trong mạng LAN

Chỉ máy chủ cần mã nguồn và môi trường biên dịch. Trong thư mục dự án trên
máy chủ, chạy hai lệnh sau bằng PowerShell để phục vụ mạng LAN tin cậy.

```powershell
wsl --exec make
wsl --exec ./build/chess_server 8080 0.0.0.0
```

Trên máy chơi, mở trình duyệt tới `http://<IPv4-LAN-máy-chủ>:8080/play`.
Ví dụ, nếu máy chủ có IP LAN 192.168.1.20 thì dùng `http://192.168.1.20:8080/play`.
Địa chỉ 127.0.0.1 luôn trỏ về chính máy đang mở trình duyệt. Với WSL dùng NAT,
cần chuyển tiếp cổng TCP 8080 từ Windows vào WSL và cho phép kết nối trong
mạng LAN qua tường lửa, hoặc chạy trên máy Linux có IP LAN trực tiếp.

Khi kết thúc ván, hai trình duyệt tự nhận log. Chọn **Tải log** để lưu bản đã
nhận xuống máy. Nếu có lỗi, chọn **Nhận lại file log** trước khi về sảnh.
=======
### Chạy server chính bằng MSYS2 trên Windows

Trên máy Minh, bộ GCC POSIX và libxcrypt đã đặt riêng trong
`build/posix-qa/`. Thư mục này nằm ngoài Git. Trên máy khác có MSYS2,
thêm `-Compiler C:\msys64\usr\bin\gcc.exe` theo đường dẫn cài đặt thực tế.
Cần GCC thuộc môi trường MSYS, gói phát triển libxcrypt và thư viện phụ thuộc.
GCC MinGW dùng cho bản lab không hỗ trợ trực tiếp server POSIX.

```powershell
Set-Location F:\laptrinhmang
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\run_online.ps1
```

Mở [trang chơi có tài khoản](http://127.0.0.1:8080/play). Dừng bằng Ctrl+C.
Mỗi kho tài khoản chỉ chạy một server chính. Dữ liệu nằm trong `data/` và `logs/`.

Để chạy thử tự động, cần Python 3, Node.js, Edge và playwright-core như hướng dẫn
bên dưới. Lệnh sau tự biên dịch bản test riêng, chọn cổng trống, tạo dữ liệu tạm
và dọn sau mỗi lượt. Có thể chạy khi server ở cổng 8080 đang hoạt động.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\run_online.ps1 -Test -Python F:\msys64\ucrt64\bin\python.exe
```

Xem [tiến độ tích hợp của Minh](docs/MINH_PROGRESS.md) và cách thử trên hai máy.
>>>>>>> minh_work

### Sảnh, lịch sử đấu và thông báo

Trên server chính, sau khi đăng nhập, chọn **Sảnh** để thách đấu hoặc **Lịch sử đấu**
để xem lại các ván đã lưu. Mỗi trang có tối đa 20 ván, mới nhất trước.
Chọn **Xem lại** để phát tự động, chọn một nước trong danh sách hoặc dùng
phím mũi tên trái và phải. Bàn cờ hiển thị theo màu quân bạn đã cầm.
Mục `MOVES` trong log ghi từng cặp nước đi bằng ký hiệu SAN như trên bàn cờ,
ví dụ `1. f3 e5` và `2. g4 Qh4#`. Các log cũ ghi tọa độ vẫn phát lại được.
Cả hai người chơi có thể chọn **Tải log** trong danh sách lịch sử hoặc khi
xem lại. Log mới chỉ ghi giờ Việt Nam (UTC+07:00) ở START_TIME và END_TIME.
Mã ván nằm trong tên file. Các log cũ vẫn tải và xem lại được.
Server đọc các file `logs/match_*.log` theo tên hai người chơi. Giữ thư mục
`logs/` cùng dữ liệu tài khoản khi chuyển máy để giữ lịch sử.

Chuông thông báo hiển thị lời mời mới, lời mời bị hủy, từ chối hoặc hết hạn.
Bấm vào thông báo để chọn đúng lời mời còn hiệu lực. Tab vẫn nhận lời mời
trong lúc xem lại. Danh sách giữ tối đa 30 thông báo của phiên trên tab đó.

## Bản thử độc lập của Minh trên cổng 8020

Nhánh làm việc của Đặng Hoàng Minh: `minh_work`.

Xem [đánh giá phase 24](docs/MINH_REVIEW_PHASE_24.md) để đối chiếu công việc
của Minh, các lỗi đã kiểm tra lại và 13 tiêu chí của hệ thống.

Nhánh này có giao diện **trang chủ → đăng nhập/đăng ký → sảnh → bàn cờ → kết quả**.
Navbar đặt Đăng nhập/Đăng ký ở góc phải; sau khi vào tài khoản sẽ hiện tên và Đăng xuất.
Bàn cờ và kết quả chỉ mở theo trạng thái trận, không có tab thường trực.

**Chơi hai người trên cùng máy** tại [`/lobby`](http://127.0.0.1:8020/lobby).
Hai tab dùng chung ván do C quản lý. Trang `/` giữ chế độ đối thủ mẫu và
`/lab` cho phép tự đi cả hai bên. Bản thử dùng dữ liệu tạm riêng.

## Chạy thử nhanh trên Windows

Máy cần có Git, GCC/MinGW-w64 hỗ trợ C11 và một trình duyệt hiện đại.
Ví dụ bên dưới dùng repo `F:\laptrinhmang` và GCC `F:\msys64\ucrt64\bin\gcc.exe` trên máy Minh.
Máy khác thay bằng đường dẫn repo/compiler thực tế, hoặc dùng `gcc` đã có trong PATH.

**Bước 1 — mở PowerShell, vào repo và chọn nhánh:**

```powershell
cd F:\laptrinhmang
git switch minh_work
```

**Bước 2 — biên dịch và chạy server thử bằng C:**

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\run_chess_lab.ps1 -Compiler F:\msys64\ucrt64\bin\gcc.exe
```

Nếu GCC đã có trong PATH, có thể dùng lệnh rút gọn:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\run_chess_lab.ps1
```

Giữ cửa sổ PowerShell này chạy. Khi thấy:

```text
Chess C rule lab: http://127.0.0.1:8020/
```

mở trình duyệt:

- **Sảnh hai người trên cùng máy** http://127.0.0.1:8020/lobby
- **Giao diện chính:** http://127.0.0.1:8020/
- **Bàn tự chơi thử luật:** http://127.0.0.1:8020/lab
- **Bản phác thảo cũ:** http://127.0.0.1:8020/preview

Có thể dùng một cửa sổ PowerShell khác để mở trang:

```powershell
Start-Process "http://127.0.0.1:8020/"
```

Nhấn **Ctrl+C** ở cửa sổ server để dừng.
Nếu trang đã được mở và server đang chạy, dùng ngay URL trên; không cần chạy
thêm một server. Sau khi cập nhật mã giao diện, nhấn **Ctrl+F5** để tải lại.

Runtime của bàn thử chỉ cần EXE C và trình duyệt. Python/Node.js chỉ cần
nếu bạn muốn chạy các bộ kiểm thử tự động.

`client/` chỉ chứa HTML/CSS/JavaScript. Server thử và các bộ kiểm thử nằm trong `tests/`.

## Thử hai người trên cùng máy tại /lobby

1. Chạy server như trên rồi mở [sảnh hai người](http://127.0.0.1:8020/lobby).
   Mở cùng địa chỉ trong một tab mới.
   Mỗi tab tự nhận một tên dạng `Player_1`, không nhập mật khẩu.
2. Tab A bấm **Thách đấu** đối thủ. Mỗi bên có 5 phút.
   Tab B có 60 giây để nhận hoặc từ chối. A có thể hủy trước khi B nhận.
   Nếu có nhiều lời mời, chọn **Lời mời tiếp theo** để xem từng lời mời.
3. B nhận lời. A cầm Trắng, B cầm Đen, mỗi bên thấy quân mình phía dưới.
   Thử lần lượt A `f2f3`, B `e7e5`, A `g2g4`, B `d8h4`. Đen thắng do chiếu hết.
4. Mở kết quả ở cả hai tab, đối chiếu log và điểm rồi bấm **Về sảnh** ở từng tab.
   Đổi bên gửi lời mời để đổi màu. Có thể đầu hàng cả khi chưa tới lượt.
5. Mở tab C để kiểm tra danh sách. Người trong trận không xuất hiện ở sảnh.
   Khi đã về sảnh, họ có thể nhận lời mời mới.

Chế độ thử dùng HTTP trên `127.0.0.1`. Server cấp tối đa 16 phiên thử,
mỗi phiên bắt đầu với 42 điểm. C xếp các phiên online theo điểm giảm dần,
bằng điểm thì phiên vào trước xếp trước. Hạng thay đổi khi có người vào, rời
hoặc kết thúc ván. Phiên, hạng và điểm chỉ tồn tại trong bộ nhớ. Đóng hoặc tải lại tab
sẽ yêu cầu rời phiên và tính đầu hàng nếu ván đang diễn ra. Khi mất liên lạc,
server thu hồi phiên sau 120 giây ở yêu cầu tiếp theo. Trận đã hết giờ được xử lý trước.
Khi server báo phiên hoặc ván không còn tồn tại, bàn cờ dừng cập nhật. Bấm
**Vào lại sảnh** để tạo phiên mới. Nếu chỉ mất kết nối tạm thời, trang vẫn thử kết nối lại.

Khi kết thúc ván ở `/lobby`, C trả điểm trước và sau trận của từng bên trong
`scores.white` và `scores.black` (hai trường `before`, `after`). Kết quả này được
giữ cho người còn xem ván kể cả khi đối thủ đã rời phiên.

Lịch sử ván hỗ trợ trên 512 lượt đi đơn. Log của trận thử nằm trong
`logs/match_<id>.log` và có thể tải từ màn hình kết quả.

## Thử giao diện mẫu tại cổng 8020

1. Bấm Đăng nhập hoặc Đăng ký trên navbar. Tên gồm 3–24 chữ/số, dấu `_` hoặc `-`.
   Mật khẩu không được xác thực với server trong bản giao diện này; đăng ký kiểm tra
   tối thiểu 6 ký tự và hai ô mật khẩu trùng nhau.
2. Sau khi vào sảnh, có sẵn một lời mời để thử Nhận lời hoặc Từ chối. Mỗi bên có 5 phút.
3. Thách đấu MinhAnh: mẫu phản hồi nhận lời sau khoảng 2 giây. QuangHuy sẽ từ chối;
   LinhChi bị vô hiệu do chênh hơn 10 bậc. Có thể hủy lời mời trước khi mẫu trả lời.
4. Vào ván, bạn cầm Trắng; đối thủ mẫu tự đi Đen. Nước sai bị C từ chối.
5. Đầu hàng hoặc hết giờ sẽ mở popup, rồi có thể xem kết quả, điểm mẫu và tải log mẫu.
6. Về sảnh để chơi ván tiếp; đăng xuất khi đang chơi sẽ hỏi xác nhận đầu hàng.

Tải lại trang đưa về trang chủ và xóa phiên giao diện mẫu. Chọn đường dẫn
**Thử chơi hai người trên máy này** nếu muốn thách đấu một tab khác.

## Cách dùng bàn tự chơi tại /lab

1. Chọn một quân của bên đến lượt rồi chọn ô đến. Chấm tròn chỉ nước hợp lệ.
2. Bạn tự đi cả Trắng và Đen, không có AI. C kiểm tra mọi nước trước khi áp dụng.
3. Có thể nhập tọa độ, ví dụ `e2e4`. Thử `e2e5` ở bàn đầu để kiểm tra từ chối.
4. **Ván mới → Phút mỗi bên → Bắt đầu** để chỉnh giờ.
   Mặc định **20 phút mỗi bên**; chỉ giờ bên đến lượt chạy.
   Có thể nhập `0.1` phút (= 6 giây) để thử hết giờ nhanh.
5. Bên hết giờ thua. Chiếu hết, hòa, hết giờ hoặc đầu hàng sẽ dừng hai đồng hồ
   và hiện popup kết quả.
6. **Đầu hàng** xử thua bên đang đến lượt ngay cả khi vẫn còn nước đi và giờ.
   Popup cho phép xem lại hoặc bắt đầu ván mới.
7. **Hoàn tác** khôi phục thế cờ và giờ đầu lượt bị hoàn tác.
   **Đảo bàn** chỉ đổi góc nhìn; **Chơi lại** tạo lại ván với giờ đang áp dụng.

Danh sách thế mẫu có nhập thành, bắt tốt qua đường, phong cấp, quân bị ghim,
chiếu hết, hết nước đi không bị chiếu và giới hạn 75 nước.
Phong cấp có thể chọn Hậu/Xe/Tượng/Mã trong hộp thoại hoặc nhập `a7a8q`.

Mỗi tab có ván riêng. Tải lại trang hoặc khởi động lại server không khôi phục
ván cũ. Bàn tự chơi không dùng tài khoản hoặc tính điểm.
Khi ván kết thúc, chọn **Tải log** trong hộp kết quả hoặc ngay trên bàn
trước khi bắt đầu ván mới. Bản này được tạo trong trình duyệt và không
lưu vào lịch sử tài khoản.

### Thử hòa trên /lab hoặc /lobby

Từ thế đầu, đi `g1f3 g8f6 f3g1 f6g8` hai vòng. Bên tới lượt có nút
**Yêu cầu hòa** vì thế đầu đã xuất hiện ba lần. Bỏ qua nút và đi thêm
hai vòng để kiểm tra tự động hòa khi thế đó xuất hiện năm lần.
Bên tới lượt cũng có thể yêu cầu hòa sau 50 nước mỗi bên liên tục không
đi tốt hoặc bắt quân. Không có yêu cầu hòa trước khi đi nước dự kiến.
Xem [phạm vi luật](docs/CHESS_LAB.md).

## Chạy kiểm thử

Chạy các lệnh sau từ thư mục repo.

### Kiểm thử C độc lập

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\run_minh.ps1 -Compiler F:\msys64\ucrt64\bin\gcc.exe
```

Kết quả đã kiểm chứng: hai nhóm `PASS` (luật cờ và sảnh) và `All 333364 checks passed.`.

### Kiểm thử HTTP, giờ và đầu hàng

Cần Python 3 và file `build/chess_lab_server.exe` được biên dịch ở bước chạy thử.
Bộ test tự mở/dừng một C server riêng; không cần dừng server đang xem trên trình duyệt.

```powershell
F:\msys64\ucrt64\bin\python.exe tests/test_chess_lab.py
```

Nếu Python nằm trong PATH thì dùng:

```powershell
python tests/test_chess_lab.py
```

Kết quả hiện tại: **37 bài test**, kết thúc bằng `OK`.

### Kiểm thử trình duyệt (tùy chọn)

Cần Node.js 22+, Microsoft Edge và server thử đang chạy ở cổng 8020.
Test giao diện chính không cần cài thêm thư viện:

```powershell
node tests/app_browser.cjs
```

Test kiểm tra navbar, biểu mẫu, lời mời, ván đấu, kết quả, tải log và bố cục desktop/mobile.
Ảnh nằm ở `build/ui-qa/`; hồ sơ Edge và log tải xuống trong lần test được tự dọn.
Có thể đặt `CHESS_APP_URL` hoặc `EDGE_PATH` nếu đổi URL/trình duyệt.

Các test ba tab của sảnh và các test bàn thử `/lab` dùng Playwright:

```powershell
npm install --prefix build/browser-qa playwright-core --ignore-scripts --no-audit --no-fund
node tests/lobby_browser.cjs
node tests/chess_lab_browser.cjs
node tests/chess_lab_clock_browser.cjs
node tests/chess_lab_resign_browser.cjs
```

Bộ test đồng hồ dùng hạn thật 6 giây nên cần chờ các lượt hết giờ.
Ảnh kiểm tra desktop/mobile được lưu trong `build/`.
Bộ test bàn thử xác nhận đủ 32 ảnh PNG tải thành công trên bàn cờ/preview và màn hình mobile.

### Kiểm tra hai vòng tự động trên Windows

Sau khi cài các công cụ ở trên, chạy lệnh này từ thư mục repo.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\run_review.ps1 -Compiler F:\msys64\ucrt64\bin\gcc.exe -Python F:\msys64\ucrt64\bin\python.exe
```

Thêm `-Rounds 1` vào cuối lệnh để chạy một vòng đầy đủ. Mặc định chạy hai vòng.
Khi chạy riêng, bộ HTTP tự dọn thư mục thử sau khi dừng tiến trình.
Script `tests/run_duy.ps1` lưu log thử ở `build/duy/logs/`, tránh ghi đè log mẫu.

Script kiểm tra **commit HEAD**, bỏ qua thay đổi chưa commit. Mỗi lần chạy
tạo thư mục riêng trong `build/review-*` để giữ log và ảnh kiểm tra. Mặc định
dùng cổng 8051 và 8052. Hai vòng lần lượt dùng `-O2` và `-O0 -g`.
Các ca web chạy trên server thử C. Thêm `-WithWSL` để chạy cả `make test` của server chính.

## Push nhánh minh_work lên GitHub

Các thay đổi đã được commit theo phase trên máy. Để đưa toàn bộ các commit
của nhánh lên GitHub, mở PowerShell và chạy:

```powershell
cd F:\laptrinhmang
git switch minh_work
git status
git remote -v
git log -5 --oneline
git push -u origin minh_work
```

- `git status` cần cho biết đang ở `minh_work`; trạng thái sạch nghĩa là mọi thay đổi đã commit.
- `origin` trỏ tới `https://github.com/vandat696/laptrinhmang.git`.
- Đăng nhập qua cửa sổ Git/GitHub nếu được yêu cầu, bằng tài khoản có quyền ghi repo.
- Lần push đầu dùng `-u` để đặt upstream. Các lần sau, khi đứng ở `minh_work`,
  có thể dùng `git push` sau khi commit thay đổi mới.

Kiểm tra sau khi push thành công:

```powershell
git status --short --branch
git branch -vv
```

Nhánh sẽ theo dõi `origin/minh_work`. Mở
[nhánh minh_work trên GitHub](https://github.com/vandat696/laptrinhmang/tree/minh_work)
để xem README và các commit. Nếu cần ghép vào main, tạo Pull Request với
base `main` và compare `minh_work`.

Nếu Git báo không có quyền ghi/403, cần chủ repo cấp quyền cộng tác,
hoặc push lên fork của tài khoản bạn.

### Tải về máy khác sau khi đã push

Nếu thư mục đích chưa tồn tại:

```powershell
git clone --branch minh_work https://github.com/vandat696/laptrinhmang.git F:\laptrinhmang
cd F:\laptrinhmang
```

Sau đó chạy lại mục “Chạy thử nhanh trên Windows”, dùng đường dẫn GCC thực tế
của máy đó.

## Lỗi thường gặp khi chạy

| Hiện tượng                                                           | Cách xử lý                                                             |
| -------------------------------------------------------------------- | ---------------------------------------------------------------------- |
| `gcc` không được nhận diện                                           | Truyền `-Compiler` trỏ đúng tới `gcc.exe` hoặc thêm GCC vào PATH       |
| Không ghi được `chess_lab_server.exe` / linker báo Permission denied | Dừng bản EXE đang chạy trước khi biên dịch lại                         |
| Báo cổng 8020 đang bận                                               | Dùng phiên đang chạy, hoặc dừng phiên cũ rồi chạy với `-Port 8021`     |
| Trang báo không kết nối bộ luật C                                    | Kiểm tra cửa sổ server còn chạy và mở đúng URL/cổng                    |
| Chưa thấy tính năng mới                                              | Nhấn Ctrl+F5; khi mã C thay đổi cần dừng, biên dịch và chạy lại server |

Nếu bản server trước được chạy nền trên chính máy này, có thể dừng đúng
EXE của repo rồi chạy lại:

```powershell
Get-Process chess_lab_server -ErrorAction SilentlyContinue |
    Where-Object { $_.Path -eq 'F:\laptrinhmang\build\chess_lab_server.exe' } |
    Stop-Process
```

Ví dụ chọn cổng khác, sau khi đã dừng EXE cũ:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\run_chess_lab.ps1 -Compiler F:\msys64\ucrt64\bin\gcc.exe -Port 8021
```

Khi đó mở http://127.0.0.1:8021/.

## Tài liệu dự án

- [Hướng dẫn chi tiết bàn thử luật](docs/CHESS_LAB.md).
- [Tiến độ và bàn giao phần Minh](docs/MINH_PROGRESS.md).
- [Đề xuất API sảnh/thách đấu của Minh — chờ nhóm thống nhất](docs/MINH_API_PROPOSAL.md).
- [Đề bài, yêu cầu và thang điểm](PROJECT_NOTES.md).
- [Thiết kế thư mục](docs/PROJECT_STRUCTURE.md).
- [Phân công nhóm](docs/TEAM_PLAN.md).
- [Hướng dẫn tài nguyên quân cờ/theme](res/README.md).

Bản Windows đã được kiểm chứng với GCC 13.2.0 và Microsoft Edge.
Có script POSIX `sh tests/run_chess_lab.sh` để chuẩn bị chạy trên Linux/macOS;
chưa xác nhận kết quả chạy trên các nền tảng đó.
