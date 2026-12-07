# AGENT-PROMPTS: prompt theo từng task

Cách dùng: mở thư mục project, chọn đúng model + effort của task, dán prompt tương ứng.
Mỗi task xong: `make` build sạch, test bằng nxlink nếu task có đụng libnx, `git commit`,
rồi mới sang task sau. Mỗi lúc chỉ một agent sửa code.

Mọi agent phải đọc trước: `AGENTS.md`, `ARCHITECTURE.md`, `STATUS.md`
(và `DESIGN-UI.md` nếu làm giao diện).

Build: nếu máy chưa cài devkitPro thì dùng Docker (xem STATUS.md mục "Cách build").

| Task | Nội dung | Model | Effort |
|---|---|---|---|
| 0 | Môi trường: git, Makefile, cấu trúc `source/` `include/` | Sonnet 5.5 | low |
| 1 | `games.cpp`: quét game, tên, icon, cache, lọc archived + màn hình lưới tạm | Opus 5.5 | high |
| 2 | `wheel.cpp`: dải thẻ case-opening | Sonnet 5.5 | medium |
| 3 | `folders.cpp` + JSON, màn FolderSelect / Assign, làm mới | Sonnet 5.5 | medium |
| 4 | `launcher.cpp`: mở game | Opus 5.5 hoặc Fable 5.2 | high |
| 5 | Giao diện theo DESIGN-UI.md, README.md, TESTING.md | Gemini Pro hoặc Sonnet 5.5 | high |
| 6 | Review cuối | Opus 5.5 (khác model đã viết nhiều code nhất) | high |

Không dùng model nhỏ (Haiku) cho task 1 và 4: dễ bịa tên hàm libnx.

---

## Task 0: Sonnet 5.5 low, môi trường
```
Đọc AGENTS.md, ARCHITECTURE.md, STATUS.md. Thiết lập môi trường:
git init, .gitignore (build/, *.elf, *.nro, *.nacp), chuyển .h vào include/ và .cpp vào source/,
Makefile theo mẫu graphics/sdl2 của devkitPro (TARGET = wheel, APP_TITLE, link SDL2,
SDL2_image, SDL2_ttf). Chạy `make` đến khi build sạch với các stub hiện có.
Cập nhật STATUS.md, commit.
```

## Task 1: Opus 5.5 high, danh sách game
```
Đọc AGENTS.md, ARCHITECTURE.md, STATUS.md. Làm games.cpp theo interface ở ARCHITECTURE.md:
dùng service ns của libnx lấy danh sách game, tên và icon; chỉ lấy game đang cài thật sự
(loại game archived); giữ texture cũ nếu title_id + version không đổi; cache icon trên SD
(sdmc:/switch/wheel/cache/), nạp lại khi version đổi. Không giữ JPEG thô của mọi game
trong RAM lâu hơn cần thiết (applet mode ít RAM).
Làm main.cpp + ui.cpp ở mức tối thiểu: khởi tạo SDL2, màn hình lưới icon + tên tạm thời
để kiểm tra dữ liệu, X làm mới, + thoát.
Đọc header libnx trước khi gọi API, không đoán tên hàm. Chỗ chưa chắc ghi TODO(verify).
Chạy `make` đến khi sạch, cập nhật STATUS.md, commit.
```

## Task 2: Sonnet 5.5 medium, dải thẻ
```
Đọc AGENTS.md, ARCHITECTURE.md, STATUS.md. Làm wheel.cpp đúng interface CaseWheel:
dải thẻ ngang kiểu case opening, tiếng tách tự tổng hợp (không dùng asset bên thứ ba). Thẻ gồm icon + tên game.
Lặp danh sách 30-60 lần, vạch chỉ ở giữa, chọn winner trước bằng randomGet64,
thẻ trúng gần cuối dải, độ lệch ngẫu nhiên trong thẻ, easing-out 6-8 giây.
Trường hợp 1 game vẫn quay, 0 game hiện thông báo. Chỉ vẽ thẻ nằm trong màn hình.
Gọi spin() lần nữa sau khi Finished phải quay lại được (không cần thêm hàm reset).
Nối vào ui.cpp: màn hình Wheel và Result ở mức chức năng.
Chạy `make` đến khi sạch, cập nhật STATUS.md, commit.
```

## Task 3: Sonnet 5.5 medium, folder
```
Đọc AGENTS.md, ARCHITECTURE.md, STATUS.md. Làm folders.cpp: sdmc:/switch/wheel/folders.json
(title ID là chuỗi hex 16 ký tự). Game mới tự vào "Chưa phân loại"; game đã xóa chỉ bị ẩn,
vẫn giữ title ID trong JSON. File thiếu/hỏng: store rỗng, không crash, không ghi đè file
hỏng khi chưa có thao tác gán. Làm màn hình FolderSelect và Assign ở mức chức năng.
Làm mới danh sách khi mở app, khi vào màn hình quay và khi bấm X.
Không đổi interface (cần đổi thì ghi lý do vào STATUS.md).
Chạy `make` đến khi sạch, cập nhật STATUS.md, commit.
```

## Task 4: Opus 5.5 high (hoặc Fable 5.2), mở game
```
Đọc AGENTS.md, ARCHITECTURE.md, STATUS.md. Làm launcher.cpp: mở game trúng từ vòng quay.
Đọc mã nguồn Sphaira và nx-hbmenu trên GitHub, xem họ launch game từ .nro như thế nào,
rồi đối chiếu với header libnx để dùng đúng API. Giải thích cách làm, giới hạn giữa
applet mode và title takeover, và xử lý thất bại (trả LaunchResult, không treo).
Chỗ nào chưa chắc thì ghi TODO(verify) và nói rõ trong STATUS.md.
Chạy `make` đến khi sạch, commit.
```

## Task 5: Gemini Pro high (hoặc Sonnet 5.5 high), giao diện
```
Đọc AGENTS.md, ARCHITECTURE.md, DESIGN-UI.md, STATUS.md. Chỉ sửa giao diện theo
DESIGN-UI.md: ui.cpp, phần vẽ của wheel.cpp, thư mục romfs/. Không đổi logic
đọc game, folder, launcher. Không dùng asset Valve/CS2. Âm thanh chỉ dùng sound.cpp có sẵn.
Font phải có glyph tiếng Việt và có giấy phép cho phép phân phối (ví dụ OFL).
Cuối cùng viết README.md (cách build, cài, dùng) và TESTING.md (checklist test
trên máy: không có game, 1 game, nhiều game, JSON hỏng, game mới cài, game đã xóa,
mở game thất bại). Chạy `make` đến khi sạch, cập nhật STATUS.md, commit.
```

## Task 6: Opus 5.5 high, review cuối
```
Review toàn bộ project như người đọc độc lập. Tìm: rò rỉ bộ nhớ (texture, icon), lỗi khi
0/1 game, JSON hỏng, icon null, API libnx dùng sai, quá RAM ở applet mode.
Liệt kê theo mức độ nghiêm trọng, sửa lỗi nặng, chạy `make`, cập nhật STATUS.md, commit.
```
