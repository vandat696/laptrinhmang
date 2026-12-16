# Phase 24 · Đánh giá phần Đặng Hoàng Minh và hệ thống cờ vua

**Ngày 16/12/2026 · Nhánh `minh_work` · Mã được thử `e5ec149`**

**Kết luận cho buổi demo.** Có thể dùng `/lobby` để thách đấu, chơi hai người,
xem kết quả, tải log và tái đấu trên một máy Windows. Năm lỗi của
[phase 17](MINH_QA_PHASE_17.md) đã có sửa đổi và kiểm tra lại trong môi trường này.
Chưa đủ bằng chứng nghiệm thu hệ thống trực tuyến theo [13 tiêu chí](../PROJECT_NOTES.md).
`server/main.c` vẫn chỉ in thông báo rồi thoát. `server/network.c` và
`server/account.c` chưa triển khai socket và tài khoản của ứng dụng chính.

## 1. Phần việc của Minh

Đối chiếu với [phân công](TEAM_PLAN.md). Hạng mục “đạt cục bộ” có kết quả kiểm tra
trong server thử C. Cột cuối ghi điều kiện để ghép với sản phẩm của nhóm.

| Phần việc                   | Đánh giá hiện tại                                                                                                           | Điều kiện nghiệm thu cuối                                                         |
| --------------------------- | --------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------- |
| Kết nối phía trình duyệt    | Đạt cục bộ. `network.js` gửi HTTP, kiểm tra dữ liệu và ID ván, có giới hạn chờ. Sảnh bỏ phản hồi cũ và tải lại sau lỗi mạng | Giao thức chung, xác thực và khôi phục phiên **(còn thiếu)**                      |
| Danh sách sẵn sàng          | Đạt cục bộ. Không hiện chính mình, người chưa xác thực, đã rời hoặc đang chơi                                               | Danh sách phiên và hạng từ tài khoản thật **(còn thiếu)**                         |
| Thách đấu                   | Đạt cục bộ. Lọc chênh hạng 10/11 ở C khi gửi và nhận. Một ca thử đổi hạng đối thủ trong lúc chờ trả lời                     | Quy tắc bằng điểm và bảng xếp hạng toàn bộ tài khoản do nhóm chốt **(còn thiếu)** |
| Xử lý lời mời               | Đạt cục bộ. Nhận, từ chối, hủy đúng người và ID. Thử 10 lần tranh chấp trong mỗi vòng, mỗi lần chỉ tạo một trận             | Chính sách khi mất kết nối và giao lại thông báo sau mất mạng **(còn thiếu)**     |
| Màn hình sảnh và chuyển bàn | Đạt cục bộ. Máy tính và cửa sổ hẹp, hai màu quân, xem log, rời ván và tái đấu                                               | Thử hai thiết bị qua mạng thật **(còn thiếu)**                                    |
| Luật và kết quả             | Qua kiểm tra sinh nước, bảo vệ vua, nước đặc biệt, chiếu hết, hòa, đồng hồ và đầu hàng                                      | Chốt phạm vi thế chết nâng cao, yêu cầu hòa trước nước dự kiến **(còn thiếu)**    |
| Tổng hợp minh chứng         | Có báo cáo này, kiểm thử tự động và [hướng dẫn chạy](../README.md#chạy-kiểm-thử)                                            | Báo cáo của Đạt và Duy cùng minh chứng trên máy nộp **(còn thiếu)**               |

### Quy ước thử cần xác nhận

- **Hạng.** Chỉ xếp các phiên đang online, gồm người đang chơi. Mỗi phiên mới có
  42 điểm. Điểm cao xếp trước, bằng điểm ưu tiên ID phiên nhỏ hơn. Đăng nhập lại
  bằng tài khoản thật và duy trì điểm qua lần khởi động sau chưa có.
- **Hòa.** Bản thử tham khảo [Điều 9 Luật cờ vua FIDE](https://handbook.fide.com/chapter/E012023).
  C lưu thế đầu và thế sau từng lượt đi, xét cả lượt, quyền nhập thành và khả năng
  bắt tốt qua đường hợp lệ. Chỉ bên tới lượt có thể yêu cầu hòa khi thế hiện tại
  xuất hiện ít nhất ba lần hoặc đủ 100 lượt đi đơn liên tiếp không đi tốt hay bắt quân.
  Tự hòa khi lặp năm lần hoặc đủ 150 lượt đi đơn, ưu tiên chiếu hết.
  Chưa mô phỏng thủ tục trọng tài và yêu cầu dựa trên nước sắp đi.
- **Phiên.** Một tab tương ứng một phiên thử, tối đa 16 phiên. Lời mời có hiệu lực
  60 giây. Khi xem kết quả, tab gửi tín hiệu duy trì phiên mỗi 30 giây.
  Sau 120 giây không nhận yêu cầu, server thu hồi phiên khi xử lý yêu cầu tiếp theo.
  Đóng hoặc tải lại tab có thể kết thúc ván như đầu hàng. Không có đăng nhập lại để tiếp tục ván.

## 2. Kiểm tra lại 5 lỗi của phase 17

| Lỗi gốc                                          | Thay đổi trên nhánh Minh                                                                        | Bằng chứng kiểm lại                                                                                                                                                                                                |
| ------------------------------------------------ | ----------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Kẹt ở lượt 513 hoặc mất lịch sử                  | Phase 20 kiểm tra chỗ trống trước khi thay đổi bàn, tăng kích thước cả dữ liệu ván, log và JSON | Đi 584 lượt hợp lệ qua HTTP, log có lượt 584. Test C riêng kiểm tra bản ghi 19.050 và từ chối ghi vượt biên mà không đổi bàn                                                                                       |
| Xác nhận rời nhưng còn trong ván khi tải bàn lỗi | Phase 19 dùng ID trận từ sảnh ngay cả khi chưa tải được bàn, đợi C xác nhận                     | Edge ngắt riêng yêu cầu trạng thái và đầu hàng. Lần đầu báo chưa xác nhận. Sau khi cho phép gửi lại, người rời về sảnh và đối thủ thắng                                                                            |
| Mất log mà không có trạng thái lỗi               | Phase 20 kiểm tra số byte ghi, lưu trạng thái ghi và chuyển cho từng người, bổ sung hàm thử lại | C mô phỏng một bên thất bại, chỉ gọi lại bên đó. Hai file tải từ Edge khớp từng byte với file C. Khi thiếu thư mục log, `logSaved=false`, tạo lại thư mục rồi lấy trạng thái đã lưu được và không đổi điểm lần hai |
| Mất popup khi đang hỏi rời ván                   | Phase 19 đóng hộp thoại rời chưa được xác nhận nếu đối thủ đã kết thúc                          | Edge kiểm tra người ở lại thấy popup thắng sau khi đối thủ đầu hàng                                                                                                                                                |
| Mất thông báo hết hạn lúc lời mời mới đến        | Phase 18 ghi sự kiện theo ID và đối thủ trước khi tái sử dụng ô lời mời                         | Test C kiểm tra 59.999 và 60.000 ms. HTTP kiểm tra hủy hai lời mời vẫn giữ đúng lời mời thứ ba                                                                                                                     |

Giới hạn 19.050 là cận dự phòng của mô hình đang dùng. Từ bàn chuẩn có nhiều nhất
16 × 6 lượt tốt tiến và 30 lần bắt quân. Mỗi sự kiện có thể đặt lại bộ đếm
150 lượt, cộng một khoảng cuối. Kiểm thử biên bộ nhớ dùng dữ liệu dựng sẵn,
còn ván 584 lượt được chơi qua bộ kiểm tra luật thật.

## 3. Đánh giá toàn hệ thống theo đề bài

| STT | Tiêu chí                     | Kết quả và phần tồn đọng                                                                                                                            |
| --- | ---------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| 1   | Truyền dòng                  | Server thử nhận header chia nhỏ, gửi đủ độ dài HTTP. Giao thức lâu dài và nhận thiếu/gộp nhiều lệnh **(còn thiếu)**                                 |
| 2   | Cơ chế I/O                   | `select` và bộ đệm riêng cho tối đa 32 yêu cầu chờ header trong server thử. Server chính và hàng đợi ghi không chặn **(còn thiếu)**                 |
| 3   | Đăng ký và quản lý tài khoản | Biểu mẫu thử có kiểm tra định dạng. Lưu tài khoản **(còn thiếu)**                                                                                   |
| 4   | Đăng nhập, quản lý phiên     | Khóa tạm theo tab. Xác thực đăng nhập, phiên tài khoản và đăng nhập lại **(còn thiếu)**                                                             |
| 5   | Danh sách sẵn sàng           | Đạt cục bộ với 16 phiên. Cần nguồn phiên thật                                                                                                       |
| 6   | Chuyển thách đấu             | Đạt cục bộ, xét vị trí hạng cả khi có biến động điểm                                                                                                |
| 7   | Nhận hoặc từ chối            | Đạt cục bộ, có kiểm tra hết hạn và lời mời cạnh tranh                                                                                               |
| 8   | Chuyển nước đi               | Đạt cục bộ, 8 ván hoạt động đồng thời, kiểm tra đúng lượt và đúng trận                                                                              |
| 9   | Kiểm tra luật                | Đạt các trường hợp đã thử. C quyết định nước hợp lệ                                                                                                 |
| 10  | Xác định kết quả             | Đạt trong phạm vi luật đã nêu. Điểm tạm +3/0/−3 đúng một lần trong các ca thử                                                                       |
| 11  | Ghi log                      | Có thời gian bắt đầu, kết thúc theo mili giây Unix trong bản thử, địa chỉ loopback và các lượt đi. IP lấy từ kết nối thực ngoài máy **(còn thiếu)** |
| 12  | Gửi kết quả và log           | HTTP trả nội dung log cùng độ dài, browser tải được file. Xác nhận nhận đủ sau sự cố mạng, thử lại qua kết nối thật **(còn thiếu)**                 |
| 13  | Xin ngừng                    | Đạt cục bộ. Đầu hàng kể cả khi chưa đến lượt, xử lý hết giờ trước lệnh trễ, trở lại sảnh và tái đấu                                                 |

Không quy đổi các kết quả cục bộ thành điểm môn học. Server thử chạy trên
`127.0.0.1`, mỗi kết nối phục vụ một yêu cầu HTTP. Thông báo được gửi kèm
phản hồi sảnh và chưa có xác nhận nhận từng sự kiện. Hàm chuyển kết quả trong
bản thử đưa log vào bộ nhớ để hai tab đọc, nên cờ gửi thành công chưa chứng minh
trình duyệt đã lưu file. Khi người chơi rời hoặc server dừng, chưa có hàng đợi
bền vững để khôi phục các lần gửi lỗi.

## 4. Bằng chứng phase 23 và đánh giá phase 24

Hai vòng chạy lại từ cùng mã đã commit bằng [run_review.ps1](../tests/run_review.ps1)
trong bản sao riêng. Cổng 8051 và 8052 được dùng cho Edge. Bộ HTTP tự chọn cổng tạm.
[README](../README.md#kiểm-tra-hai-vòng-tự-động-trên-windows) có lệnh chạy lại và công cụ cần cài.

| Hạng mục                                                        | Vòng 1 · GCC -O2          | Vòng 2 · GCC -O0 -g       |
| --------------------------------------------------------------- | ------------------------- | ------------------------- |
| Kiểm tra cú pháp JavaScript và biên dịch server chính           | Qua                       | Qua                       |
| Luật và sảnh C                                                  | 333.364 phép kiểm tra đạt | 333.364 phép kiểm tra đạt |
| Kiểm thử vòng đời trận của Duy                                  | Qua                       | Qua                       |
| Kiểm thử tích hợp C bổ sung                                     | Qua                       | Qua                       |
| HTTP                                                            | 37/37 · 19,895 giây       | 37/37 · 20,589 giây       |
| Edge · sảnh ba tab, giao diện chính, tự chơi, đồng hồ, đầu hàng | 5/5                       | 5/5                       |

- Cả hai vòng đều tạo đủ 16 phiên, từ chối phiên thứ 17, thử 8 trận đồng thời,
  xác minh người thắng và đối chiếu log. Mỗi vòng thử 10 cặp yêu cầu nhận lời
  đồng thời. Số 333.364 gồm các lần kiểm tra trong đếm cây nước đi, không
  phải số ván độc lập.
- Ngoài script, đã kiểm tra yêu cầu hòa và hoàn tác ở độ rộng 390 px trên
  `/lab`, thử lưu lại log khi thư mục đích xuất hiện trở lại, và chạy
  GCC 13.2.0 `-fanalyzer` cho `chess.c`, `lobby.c`, `game.c`, `log.c`
  cùng `tests/lobby_lab.c`. Không phát hiện cảnh báo ở năm tệp này.
- Trong năm lượt đo bổ sung, trong lúc một kết nối chưa gửi xong header,
  yêu cầu thứ hai đều nhận được danh sách **trước** khi kết nối đầu gửi nốt.
  Máy đo ghi nhận 0–16 ms theo độ phân giải của đồng hồ thử. Đây là quan sát
  trên localhost. Chưa đo tải dài hạn hoặc tốc độ trên LAN.

## 5. Thứ tự nghiệm thu tiếp theo

1. **Đạt** cung cấp tài khoản, phiên đã xác thực, nguồn thứ hạng toàn hệ thống,
   API cập nhật điểm và server phục vụ nhiều kết nối **(còn thiếu)**.
2. **Cả nhóm** chốt định dạng thông điệp, quy tắc phiên mất mạng, hòa nâng cao
   và thứ tự khi bằng điểm. **Duy** tổng hợp đặc tả chung **(còn thiếu)**.
3. **Minh** thay dữ liệu thử trong `/lobby` bằng các phiên thật, nối đường truyền
   chung vào `network.js`, kiểm tra lại ranh giới 10/11 bậc và nhận lời cạnh tranh.
   Việc này cần đầu vào ở bước 1 và 2 **(còn thiếu)**.
4. **Duy và Đạt** xác nhận giao log tới hai tài khoản, khôi phục sau ngắt mạng
   và bảo đảm không ghi điểm lại khi thử lại **(còn thiếu)**.
5. **Minh tổng hợp** bài chạy trên hai máy và tài khoản thứ ba quan sát sảnh,
   so điểm sau đăng nhập lại và so byte log tải về ở hai máy. Chạy lại trên
   nền tảng nộp bài và ghép minh chứng từ ba thành viên **(còn thiếu)**.

Các sửa đổi ở mã trận, log, header và giao diện chung được thực hiện trên
`minh_work`. Cần Đạt và Duy cùng xem trước khi nhập vào nhánh chung. Chưa thử
Linux, điện thoại vật lý hoặc kết nối ngoài máy. Báo cáo không xác nhận điểm số.
