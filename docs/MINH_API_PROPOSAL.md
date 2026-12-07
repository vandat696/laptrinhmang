# Đề xuất giao tiếp sảnh và thách đấu của Minh

**Trạng thái: bản đề xuất để nhóm thống nhất, chưa phải giao thức đang chạy.**
Ngày: 07/12/2026. Chủ phần: Đặng Hoàng Minh.
Duy tổng hợp giao thức chính thức; Đạt tổng hợp khai báo chung vào server.h.

## Hiện trạng và đầu vào

| Thành phần | Hiện trạng | Đầu vào cần để ghép thật |
| --- | --- | --- |
| server/lobby.c | Có danh sách, giới hạn hạng, gửi/nhận/từ chối/hết hạn và callback tạo trận | Phiên/thứ hạng thật của Đạt **(còn thiếu)** |
| client/lobby.js | GUI và phản hồi mẫu bằng setTimeout | Sự kiện danh sách/lời mời từ server **(còn thiếu)** |
| client/network.js | HTTP adapter cho API bàn cờ thử | Kết nối và điều phối thông điệp tài khoản/sảnh **(còn thiếu)** |
| server/server.h | Khung khai báo | Kiểu dữ liệu/API chung được nhóm chốt **(còn thiếu)** |
| Callback tạo trận | LobbyCreateGame(context, challenger, recipient), trả 1/0 | Triển khai game.c và cách lấy ID trận/màu quân của Duy **(còn thiếu)** |
| Giao thức chính thức | Chưa có docs/PROTOCOL.md | Cả nhóm xác nhận nội dung, Duy tổng hợp **(còn thiếu)** |

Không thay đổi chữ ký hàm chung hoặc mã của Đạt/Duy trong phase 12.
Các tên lệnh và trường dưới đây là ví dụ để trao đổi, cần được nhóm xác nhận.

## 1. Quy tắc chung đề xuất

- Payload ứng dụng dùng JSON. Cách vận chuyển, endpoint và cách tạo phiên do
  cả nhóm chốt với Đạt **(còn thiếu)**. WebSocket hiện là đề xuất trong tài liệu;
  chưa có server WebSocket được triển khai.
- Server xác định người gửi từ phiên đã đăng nhập gắn với kết nối.
  Client không tự khai người gửi, thứ hạng, điểm hay trạng thái đang chơi.
- Mỗi yêu cầu có requestId để ghép đúng phản hồi. Sự kiện từ server không
  bắt buộc có requestId. Khi kết nối mất, kết thúc trạng thái chờ ở GUI và
  lấy lại snapshot sau khi phiên hợp lệ được thiết lập.
- playerId tương ứng ID phiên của LobbyPlayer.id và thay đổi khi đăng nhập lại.
  inviteId truyền dưới dạng chuỗi số thập phân vì C đang dùng uint64_t.
  Kiểu gameId do Duy/cả nhóm chốt **(còn thiếu)**; không đổi API lab đang dùng số.
- Có một điểm tiếp nhận/điều phối thông điệp ở network.js; các màn hình gọi
  hàm gửi chung. Phía server cũng có một nơi đọc mỗi socket.
- Tên/mật khẩu/phiên và điểm thuộc module của Đạt. Lời mời/sảnh thuộc Minh.
  Game, màu quân, kết quả và log thuộc Duy.

## 2. Các nhóm thông điệp cần có

| Nhóm | Client gửi | Server phản hồi/sự kiện | Minh cần xử lý |
| --- | --- | --- | --- |
| Danh sách | lobby.list | lobby.list.result; lobby.updated | Render snapshot người sẵn sàng, loại chính mình |
| Gửi lời mời | challenge.send | challenge.send.result; challenge.received | Hiện đang chờ, bên nhận hiện Nhận/Từ chối |
| Trả lời | challenge.reply | challenge.reply.result; challenge.declined hoặc match.started | Thu lời mời, báo lỗi hoặc chuyển bàn cờ theo sự kiện trận |
| Hủy lời mời | challenge.cancel | challenge.cancel.result; challenge.cancelled | Chỉ người mời được hủy lời mời đó |
| Hết hạn | Không do client quyết định | challenge.expired | Xóa trạng thái chờ, hiển thị hết hạn |
| Thay đổi sẵn sàng | Không do client tự khai | lobby.updated; challenge.cancelled | Cập nhật khi đăng xuất, mất mạng hoặc vào/kết thúc trận |

Tên sự kiện chỉ là đề xuất. Chưa tạo handler hay endpoint thật cho bảng này.

## 3. Ví dụ yêu cầu/phản hồi

Lấy danh sách sau khi phiên đăng nhập hợp lệ:

```json
{"type":"lobby.list","requestId":"m-001","payload":{}}
```

```json
{
  "type":"lobby.list.result",
  "requestId":"m-001",
  "ok":true,
  "payload":{
    "players":[{"playerId":17,"name":"MinhAnh","rank":16,"score":48}]
  }
}
```

Chuyển lời mời; thời lượng ván mặc định 20 phút mỗi bên:

```json
{
  "type":"challenge.send",
  "requestId":"m-002",
  "payload":{"toPlayerId":17,"durationMs":1200000}
}
```

Phản hồi thành công cho người gửi, và sự kiện riêng cho người nhận:

```json
{
  "type":"challenge.send.result",
  "requestId":"m-002",
  "ok":true,
  "payload":{"inviteId":"1","toPlayerId":17,"expiresInMs":60000}
}
```

```json
{
  "type":"challenge.received",
  "payload":{
    "inviteId":"1",
    "from":{"playerId":12,"name":"Minh","rank":18},
    "durationMs":1200000,
    "expiresInMs":60000
  }
}
```

60000 ms là ví dụ theo GUI mẫu; thời hạn lời mời, giới hạn thời lượng ván,
quy tắc bằng hạng và việc kiểm tra lại hạng lúc nhận lời cần nhóm xác nhận
**(còn thiếu)**. expiresInMs do server tính; trình duyệt chỉ hiển thị đếm ngược.

Người nhận trả lời, người gửi hủy:

```json
{"type":"challenge.reply","requestId":"m-003","payload":{"inviteId":"1","accept":true}}
{"type":"challenge.reply","requestId":"m-004","payload":{"inviteId":"1","accept":false}}
{"type":"challenge.cancel","requestId":"m-005","payload":{"inviteId":"1"}}
```

Ví dụ lỗi theo enum đang có trong minh.h:

```json
{
  "type":"challenge.send.result",
  "requestId":"m-002",
  "ok":false,
  "error":{"code":"LOBBY_RANK_GAP"}
}
```

GUI ánh xạ code thành thông báo tiếng Việt; không suy ra thành công chỉ từ
việc bấm nút. Lỗi chuẩn cần nhóm thống nhất **(còn thiếu)**, có thể dùng các mã
hiện có: LOBBY_INVALID, LOBBY_UNAVAILABLE, LOBBY_RANK_GAP, LOBBY_DUPLICATE,
LOBBY_FULL, LOBBY_NOT_FOUND, LOBBY_FORBIDDEN, LOBBY_EXPIRED, LOBBY_CREATE_FAILED.

## 4. Cách ghép với code C hiện có

1. Đạt chuyển yêu cầu đã nhận đủ tới handler phù hợp và cung cấp người gửi
   từ phiên server. Không nhận actor/from từ dữ liệu client.
2. Minh lấy snapshot LobbyPlayer[] từ trạng thái thật, gọi lobby_list hoặc
   lobby_challenge/lobby_reply bằng ID phiên tin cậy.
3. Giới hạn 10 bậc được quyết định ở C theo vị trí xếp hạng. GUI có thể vô
   hiệu nút để hỗ trợ sử dụng; server vẫn phải kiểm tra.
4. Khi nhận lời, callback của Duy kiểm tra lại hai người rảnh, tạo đúng một
   trận và đánh dấu cả hai đang chơi trước khi trả 1. Trả 0 giữ nguyên trạng thái.
5. Chữ ký callback hiện chỉ trả 1/0; cách trao ID trận và màu quân cho handler
   gửi match.started cần Duy/cả nhóm chốt **(còn thiếu)**.
6. Thao tác đọc trạng thái, kiểm tra và tạo trận phải cùng event loop hoặc
   dưới cùng cơ chế khóa nếu nhóm chọn đa luồng.
7. Minh gọi lobby_expire theo thời gian đơn điệu cùng đơn vị TTL; gọi
   lobby_remove_player khi rời sảnh/mất kết nối. Handler giữ thông tin lời
   mời cần báo trước khi thay đổi để gửi sự kiện hủy/hết hạn đúng client.
8. lobby_remove_player hủy mọi lời mời liên quan một người. Nó không thay thế
   thao tác hủy một lời mời theo inviteId. Hàm hủy riêng và test quyền người
   mời trong lobby.c **(còn thiếu)**; đây là việc Minh có thể làm độc lập ở mốc sau.
9. Sau thay đổi online/đang chơi, server phát snapshot danh sách mới;
   nguồn sự kiện đăng nhập/đăng xuất của Đạt và vòng đời trận của Duy **(còn thiếu)**.

## 5. Tiêu chí nghiệm thu khi ghép

- Hai phiên thật nhìn thấy đúng danh sách sẵn sàng, không có chính mình.
- Chênh 10 bậc gửi được, 11 bậc bị C từ chối.
- Lời mời trùng/ngược chiều không tạo trạng thái lặp.
- Chỉ người nhận được trả lời; chỉ người mời được hủy đúng inviteId.
- Lời mời hết hạn hoặc đối thủ không còn sẵn sàng không tạo được trận.
- Nhận lời đồng thời chỉ tạo một trận; hai client nhận cùng gameId.
- Khi một người vào trận, những lời mời liên quan được thu hồi ở các client.
- Mất kết nối và kết nối lại không giữ GUI chờ một lời mời đã mất hiệu lực.
- Ca kiểm tra có lỗi và thành công được ghi vào báo cáo phần Minh.

## 6. Việc bàn giao để xác nhận

| Người | Đầu vào cần xác nhận/cung cấp |
| --- | --- |
| Minh | Ví dụ JSON, handler sảnh, GUI và ánh xạ lỗi; đề xuất này đã có |
| Đạt | Transport/endpoint, phiên tin cậy, nguồn thứ hạng, hàm gửi và dispatch **(còn thiếu)** |
| Duy | Hàm tạo trận thật, dữ liệu match.started, màu quân và thông báo vòng đời trận **(còn thiếu)** |
| Cả nhóm | Xác nhận giao thức, TTL, giới hạn và chính sách mất kết nối **(còn thiếu)** |

Phase 12 chỉ chuẩn bị hợp đồng để trao đổi. Các luồng giả lập trong
client/lobby.js và API bàn cờ thử vẫn giữ nguyên trong lúc chờ ghép.
