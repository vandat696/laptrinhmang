# Tài nguyên giao diện cờ vua

Bộ quân PNG trong `pieces/` đang được dùng trên bàn tự chơi và giao diện preview thông qua `client/pieces.js`.

```text
res/
├── pieces/
│   ├── white/    # 6 hình quân Trắng
│   └── black/    # 6 hình quân Đen
└── themes/       # Hình bàn cờ, nền hoặc mẫu giao diện yêu thích
```

## Hình quân cờ

Bộ hiện tại có 12 ảnh PNG trong suốt, kích thước 128×128. Tên file dùng tiền tố `white-` hoặc `black-`:

| Quân  | Tên file gợi ý                      |
| ----- | ----------------------------------- |
| Vua   | white-king.png / black-king.png     |
| Hậu   | white-queen.png / black-queen.png   |
| Xe    | white-rook.png / black-rook.png     |
| Tượng | white-bishop.png / black-bishop.png |
| Mã    | white-knight.png / black-knight.png |
| Tốt   | white-pawn.png / black-pawn.png     |

Ví dụ: `pieces/white/white-king.png` là vua Trắng, `pieces/black/black-king.png` là vua Đen. Giữ nguyên tên file khi thay ảnh để giao diện nạp đúng quân.

Ưu tiên PNG nền trong suốt, khung vuông và cùng kích thước để dễ căn trên bàn cờ. Nếu bộ có sẵn dùng SVG, ảnh ghép hoặc tên khác thì cứ giữ nguyên; sẽ xem và điều chỉnh cách nạp khi tích hợp.

## Theme

Đặt ảnh nền, ảnh bàn cờ hoặc ảnh mẫu giao diện vào themes. Có thể thêm file ghi chú màu sắc bạn muốn. Chưa cần chuẩn bị CSS hoặc file cấu hình theo một công nghệ cụ thể.

`output/chess-desktop-preview.html` dùng chung bộ quân PNG này; màu sắc và bố cục vẫn là bản phác thảo. Có thể mở preview qua `/preview` trên server thử hoặc mở file HTML trực tiếp trong repo.
