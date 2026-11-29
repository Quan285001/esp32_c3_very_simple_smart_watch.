# PROJECT HANDOFF — ESP32-C3 SMART WATCH + WATCH FACE STUDIO

> **Mục đích:** Hồ sơ bàn giao tổng hợp để một AI khác, reviewer hoặc contributor có thể hiểu dự án mà không phải đoán ngữ cảnh từ các cuộc trò chuyện cũ.
>
> **Ngôn ngữ:** Tiếng Việt. Giữ nguyên tên API, symbol, file, giao thức và thuật ngữ kỹ thuật bằng tiếng Anh khi cần.
>
> **Repository:** \`Quan285001/esp32_c3_very_simple_smart_watch.\`
>
> **Branch đang phát triển:** \`firmware/phase0-foundation\`
>
> **Ngày rà soát nội dung:** 2026-11-29
>
> **Source snapshot được rà soát trước lần cập nhật hồ sơ này:** \`10ca06c28762bb5e8173e8c0bbdac7b25957b05c\`
>
> **Trạng thái sản phẩm:** Đang ở Phase 0 — nền móng, kiểm tra giao thức và xác minh ràng buộc. Đây chưa phải firmware của một chiếc đồng hồ hoàn chỉnh.
>
> **Cảnh báo:** Hồ sơ này là bản đồ dự án, không thay thế source code, tài liệu kỹ thuật chuyên sâu, test logs hoặc kết quả đo trên phần cứng. Nếu có mâu thuẫn, hãy ưu tiên source hiện tại, test mới nhất và quyết định kỹ thuật mới hơn; sau đó cập nhật hồ sơ.

---

# 0. Cách AI tiếp nhận dự án

Đây là phần quan trọng nhất nếu AI mới được giao tiếp tục dự án.

## 0.1. Đọc theo thứ tự

1. \`README.md\` — mục tiêu, build system và cách chạy cơ bản.
2. File này — ngữ cảnh tổng thể, hiện trạng, mục tiêu, vấn đề và kế hoạch.
3. \`docs/phase0/PHASE0_STATUS.md\` — trạng thái Phase 0 và bằng chứng CI.
4. \`docs/phase0/WFS_V1_AUDIT.md\` — hợp đồng WFS v1 được soi từ frontend.
5. \`docs/phase0/WFS_JSON_PARSER_DECISION.md\` — quyết định thử nghiệm parser manifest.
6. \`docs/phase0/DISPLAY_BENCHMARK.md\` — kế hoạch chọn driver, buffer và benchmark màn hình.
7. \`docs/phase0/BOARD_CONFIGURATION.md\`, \`HARDWARE_PREFLIGHT.md\`, \`HARDWARE_BOOT_CHECKLIST.md\` — cấu hình và kiểm tra phần cứng.
8. Đọc source thực tế trước khi sửa: đặc biệt \`main/app_main.cpp\`, \`main/wfs/wfs1_package_reader.*\`, \`web/app.js\`, \`web/device-compatibility.js\`.

Không chỉ đọc hồ sơ rồi tự triển khai. Hãy kiểm tra branch và commit hiện tại trước khi thay đổi code.

## 0.2. Quy tắc bằng chứng

Luôn phân biệt rõ các trạng thái sau:

| Trạng thái | Ý nghĩa |
|---|---|
| IDEA | Ý tưởng, chưa nghiên cứu hoặc triển khai. |
| DECIDED | Đã chọn hướng thử nghiệm/thiết kế, chưa có code hoàn chỉnh. |
| SOURCE-INSPECTED | Đã đọc source/API và ghi nhận kết quả, chưa chạy thử. |
| IMPLEMENTED | Đã có code trong repository. |
| HOST-TESTED | Đã chạy test trên máy tính, không đồng nghĩa chạy trên ESP32. |
| CI-BUILD-PASS | GitHub Actions build thành công, không chứng minh runtime. |
| HARDWARE-TESTED | Đã chạy trên đúng bo mạch/phần cứng và có log hoặc kết quả quan sát. |
| BLOCKED | Chưa thể kiểm chứng vì thiếu phần cứng, dữ liệu hoặc điều kiện. |
| NOT STARTED | Chưa bắt đầu. |

Không được đổi “CI build pass” thành “đã chạy trên ESP32”. Không được gọi driver hoạt động chỉ vì compile/link thành công. Không được mô tả kiến trúc dự kiến như tính năng đã có.

## 0.3. Cách làm việc với chủ dự án

- Chủ dự án muốn làm từng bước nhỏ, có kiểm tra và có kết quả rõ ràng.
- Sau mỗi bước: chạy test/build phù hợp, đọc lại phần vừa sửa, rà soát các đường đi liên quan, sửa lỗi phát hiện được và chạy lại.
- Báo cáo kết quả bằng các nhãn PASS / FAIL / INCOMPLETE / BLOCKED.
- Không tuyên bố “không còn lỗi” hoặc “đã test phần cứng” nếu không có bằng chứng.
- Có thể chủ động đề xuất đổi tên, tách, gộp, di chuyển hoặc tái cấu trúc file khi có lý do kỹ thuật rõ ràng. Phải giải thích tác động, giữ tương thích khi có thể, cập nhật tài liệu và kiểm tra các phần bị ảnh hưởng.
- Không tạo nhiều lớp wrapper/module chỉ để trông có vẻ chuyên nghiệp. Mỗi file nên có vai trò dễ hiểu, tên dễ tìm.
- Giải thích thuật ngữ khó bằng lời dễ hiểu khi trao đổi với chủ dự án. Không biến phản hồi thành một bài giảng quá hàn lâm.
- Không tạo ZIP nếu không được yêu cầu. Chủ dự án muốn tài liệu được viết trực tiếp trong repository.
- Không hỏi người dùng cắm board hoặc chạy lệnh phần cứng quá sớm. Hiện tại có thể tiếp tục source audit, host tests và CI.
- Trước khi flash firmware hoặc chốt flash/partition, nhắc chủ dự án chạy:
  \`esptool --chip esp32c3 -p PORT flash-id\`
  để xác định dung lượng Flash thực tế. Người dùng hiện chưa có board sẵn để làm việc này.

## 0.4. Cách đọc các phần tương lai

Các mục “Planned”, “Candidate”, “Future” trong hồ sơ không phải lệnh phải triển khai ngay. Phase 0 vẫn là ưu tiên hiện tại. Ý tưởng dài hạn chỉ được đưa vào roadmap sau khi xem xét lợi ích, độ khó, RAM, Flash, CPU, điện năng, rủi ro và điều kiện tiên quyết.

---

# 1. Mục tiêu và định hướng sản phẩm

## 1.1. Mục tiêu tổng thể

Xây dựng một chiếc smartwatch tự phát triển dựa trên ESP32-C3, đi kèm ứng dụng web Watch Face Studio (WFS) để người dùng tạo, tùy chỉnh và chuyển mặt đồng hồ sang thiết bị.

Đây là dự án phần cứng + firmware + ứng dụng web, không chỉ là một bản firmware hiển thị giờ.

## 1.2. Trải nghiệm mong muốn

- Màn hình tròn GC9A01, độ phân giải logic 240×240, màu RGB565.
- Watch Face Studio chạy trong trình duyệt, ưu tiên offline-first/PWA và không bắt buộc tài khoản cloud.
- Người dùng chọn template, tùy chỉnh mặt đồng hồ, hình nền và các thành phần được hỗ trợ.
- Web kiểm tra thiết kế theo khả năng thực tế của thiết bị trước khi gửi.
- Web đóng gói thiết kế thành WFS1 binary package; firmware không phải parse một cây JSON thiết kế lớn để render.
- Kết nối điện thoại/trình duyệt với đồng hồ qua BLE để truyền mặt đồng hồ.
- Firmware xác minh gói, lưu vào vùng chưa hoạt động, kiểm tra lại rồi mới chuyển mặt đồng hồ đang dùng.
- Nếu truyền lỗi, mất điện hoặc gói mới không hợp lệ, mặt đồng hồ đang hoạt động phải được giữ nguyên.
- Sau khi boot hoàn tất, Bluetooth phải tắt để tiết kiệm pin; không để BLE luôn bật chỉ để chờ kết nối.
- Về lâu dài có thể bổ sung thời tiết, đồng bộ thời gian, ảnh nền, font riêng, animation và các tính năng khác sau khi nền tảng ổn định.

## 1.3. Mục tiêu kỹ thuật không được đánh đổi

1. **Ổn định trước, tốc độ sau.** Không hy sinh khả năng phục hồi để lấy tốc độ truyền hoặc hiệu ứng.
2. **RAM có giới hạn rõ ràng.** ESP32-C3 không có PSRAM; mọi buffer lớn phải có lý do và số liệu.
3. **Không phá mặt đồng hồ đang hoạt động.** Gói mới chỉ được kích hoạt sau khi nhận, xác minh và lưu thành công.
4. **Có thể phục hồi.** Firmware cần fallback face độc lập với hai slot mặt đồng hồ trên filesystem.
5. **Giao thức có kiểm chứng.** Web và firmware phải dùng cùng hợp đồng dữ liệu, có golden fixtures và test đối chiếu.
6. **Không phụ thuộc cloud để sử dụng chức năng cốt lõi.**
7. **Dễ đọc và dễ sửa.** File, module, cấu hình và trách nhiệm phải dễ tìm.
8. **Không over-engineering.** Chỉ tạo abstraction khi nó giải quyết một vấn đề thật.
9. **Tách quyết định khỏi giả định.** Chưa đo thì không gọi là tối ưu; chưa thử trên board thì không gọi là hoạt động.

## 1.4. Định hướng Watch Face Studio

Frontend hiện là ứng dụng HTML/CSS/JavaScript thuần, không dùng React, Vue hay Vite. Mặt đồng hồ hiện tập trung vào hệ template và các thành phần đã định nghĩa, thay vì một editor tự do hoàn chỉnh.

Định hướng giao diện từng được tham khảo từ Google Photos, Nothing OS, Canva, Garmin, Apple và Samsung. Đây là nguồn cảm hứng giao diện, không phải dependency.

Mục tiêu sản phẩm dài hạn có thể tiến tới editor tự do kiểu PowerPoint (thêm, di chuyển, chỉnh kích thước, lớp, thuộc tính). Tuy nhiên, không ép Phase 0 hoặc firmware phải thay đổi để phục vụ editor tương lai.

---

# 2. Ranh giới repository và lịch sử dự án

## 2.1. Repository hiện tại

- Repository mới: \`Quan285001/esp32_c3_very_simple_smart_watch.\`
- Branch làm việc: \`firmware/phase0-foundation\`
- Firmware trong repository này được xây dựng từ đầu.

## 2.2. Repository cũ — chỉ là tài liệu tham khảo phần cứng

Repository cũ:
\`Quan285001/esp32_very_simple_smart_watch.\`

Quy tắc bắt buộc:

- Không sao chép firmware cũ sang repo mới.
- Không lấy kiến trúc firmware cũ làm nền tảng mặc định.
- Không mang PlatformIO, TFT_eSPI, ArduinoJson, patch script, partition hay các cài đặt build cũ sang repo mới một cách máy móc.
- Chỉ dùng \`platformio.ini\` cũ để tham khảo sơ đồ chân/phần cứng đã từng sử dụng.
- Mọi thư viện hoặc thiết lập cũ muốn dùng lại đều phải được đánh giá độc lập với ESP-IDF hiện tại.

Nguồn pin cũ: https://github.com/Quan285001/esp32_very_simple_smart_watch./blob/main/platformio.ini

## 2.3. Vì sao tạo repository mới

Mục tiêu là có nền firmware rõ ràng, có thể kiểm soát kiến trúc, RAM, giao thức và khả năng phục hồi thay vì bê nguyên hệ thống cũ qua. Frontend được giữ lại làm cơ sở sản phẩm; firmware mới được thiết kế độc lập.

Trong tương lai chủ dự án có thể làm thêm một chiếc đồng hồ cho em họ. Điều này khuyến khích code rõ ràng, dễ sửa và tránh gắn mọi thứ vào một bo mạch cụ thể. Tuy nhiên, đây chưa phải yêu cầu xây framework đa thiết bị hoặc tái cấu trúc toàn bộ ngay từ đầu.

---

# 3. Phần cứng mục tiêu và các thông số chưa được xác nhận

## 3.1. Phần cứng dự kiến

| Thành phần | Giá trị / trạng thái |
|---|---|
| Board | ESP32-C3 DevKitM-1 |
| CPU | RISC-V đơn nhân, tối đa 160 MHz |
| SRAM | Khoảng 400 KB internal SRAM; không giả định có PSRAM |
| Màn hình | GC9A01 SPI, tròn, 240×240 |
| Pixel format | RGB565, 16 bit/pixel |
| SPI SCLK | GPIO4 |
| SPI MOSI | GPIO6 |
| SPI MISO | Không dùng, \`-1\` |
| SPI CS | GPIO7 |
| Display DC | GPIO2 |
| Display RESET | GPIO3 |
| BOOT button | GPIO9 |
| SPI clock | 40 MHz là giá trị cũ để thử nghiệm, chưa được xác nhận trên driver mới |
| Flash | Chưa đo dung lượng thực tế |
| PSRAM | Không có/không giả định |

Các chân đang được gom trong \`main/include/board_config.h\`. Giá trị trong file vẫn mang tính tạm thời cho đến khi xác nhận bo mạch, dây nối và mức logic lúc reset.

## 3.2. Vấn đề GPIO strapping

GPIO2, GPIO8 và GPIO9 có liên quan đến trạng thái strapping khi ESP32-C3 reset. GPIO2 đang được dùng làm DC màn hình, GPIO9 là BOOT.

Rủi ro:
- Mạch màn hình hoặc nút nhấn có thể kéo chân về mức không mong muốn trong lúc reset.
- Board có thể boot sai chế độ hoặc không vào được download mode.
- Compile-time pin check không phát hiện được lỗi điện học này.

Giải pháp:
- Đọc schematic/revision của đúng board.
- Đo mức GPIO2/GPIO8/GPIO9 trong lúc reset/boot.
- Kiểm tra boot bình thường, BOOT/download mode và nhiều lần reset.
- Chỉ xác nhận pin map sau khi có kết quả phần cứng.

Trạng thái: **BLOCKED — chưa có kết quả đo vật lý**. Không dừng host-side development chỉ vì thiếu phép đo này; chỉ chặn các quyết định phụ thuộc phần cứng.

## 3.3. Flash và partition

CI hiện build theo cấu hình mặc định 2 MB của ESP-IDF. Đây không phải bằng chứng board thật có 2 MB Flash.

Chưa chốt:
- Dung lượng Flash thực tế/JEDEC ID.
- Partition table cuối cùng.
- Dung lượng dành cho NVS.
- Dung lượng filesystem.
- A/B face slots và staging.
- Có cần OTA hay không.

Không được tự chốt partition hoặc flash-size trước khi có \`flash-id\` và tính toán dung lượng thực tế. Trước lần flash đầu tiên, nhắc người dùng chạy:

\`\`\`bash
esptool --chip esp32c3 -p PORT flash-id
\`\`\`

Sau đó mới xác định flash-size, partition layout và dung lượng lưu trữ có thể sử dụng.

---

# 4. Build system và môi trường phát triển

## 4.1. Build system chính thức của repo mới

**ESP-IDF CMake là build system duy nhất của repository mới.**

Các file hiện tại:
- Root \`CMakeLists.txt\`: nạp ESP-IDF project CMake.
- \`main/CMakeLists.txt\`: đăng ký component và source firmware.
- \`main/idf_component.yml\`: khai báo component dependency.
- \`sdkconfig.defaults\`: cấu hình mặc định.
- \`dependencies.lock\`: khóa dependency graph đã resolve.

Lệnh build:
\`\`\`bash
. "$IDF_PATH/export.sh"
idf.py set-target esp32c3
idf.py build
\`\`\`

PlatformIO không phải build system của repo mới. Không thêm \`platformio.ini\` vào repo mới chỉ để định nghĩa chân GPIO; phần đó thuộc \`board_config.h\`.

## 4.2. Framework baseline

- ESP-IDF 5.3.2.
- Arduino-ESP32 3.1.2 dưới dạng managed ESP-IDF component.
- ESP-IDF \`app_main()\` kiểm soát startup.
- Arduino autostart bị tắt.
- \`initArduino()\` được gọi rõ ràng trong smoke test.
- CI dùng container \`espressif/idf:v5.3.2\`.

Đây là baseline có thể build lặp lại, không phải cam kết không bao giờ nâng version. Nâng framework phải làm theo nhánh/experiment riêng, khóa dependency, build và regression test.

## 4.3. CI hiện có

| Workflow | File | Nhiệm vụ |
|---|---|---|
| Firmware build | \`.github/workflows/firmware-build.yml\` | Build ESP32-C3 bằng ESP-IDF 5.3.2 và in dependency lock. |
| Firmware host tests | \`.github/workflows/firmware-host-tests.yml\` | Compile C++17 host tests với strict warnings và OpenSSL. |
| Frontend tests | \`.github/workflows/frontend-tests.yml\` | Chạy test JavaScript/frontend. |

Các workflow chỉ kiểm tra những gì được cấu hình trong job. CI xanh không thay thế hardware test.

## 4.4. Dependency lock

Root \`dependencies.lock\` được commit, chứa dependency graph của main baseline. Tài liệu status từng ghi nhận 26 component entries. GC9A01 experiment có lock riêng vì dependency graph khác.

Không xóa lockfile hoặc để CI tự resolve version mới mà không review. Khi thay đổi dependency:
1. Ghi rõ lý do.
2. Pin version phù hợp.
3. Resolve lock.
4. Build bằng lock đã commit.
5. Kiểm tra các workflow liên quan.
6. Ghi kết quả và rollback path.

---

# 5. Cấu trúc repository hiện tại

Cây dưới đây được tổng hợp từ nội dung branch đã rà soát. Các file binary được liệt kê theo tên; không cố đọc binary như text.

\`\`\`text
repository-root/
├── .github/
│   └── workflows/
│       ├── firmware-build.yml
│       ├── firmware-host-tests.yml
│       └── frontend-tests.yml
├── .vscode/
│   └── extensions.json
├── index.html
├── web/
│   ├── app.js
│   ├── device-compatibility.js
│   ├── device-profile.js
│   ├── glyph-atlas.js
│   ├── styles.css
│   ├── template-studio.css
│   ├── template-studio.js
│   └── watch-face-catalog.js
├── shared/
│   └── schemas/
│       ├── device-profile.schema.json
│       ├── watch-face-project.schema.json
│       ├── watch-face.schema.json
│       ├── wfs-v1-capabilities.schema.json
│       └── examples/
├── main/
│   ├── app_main.cpp
│   ├── CMakeLists.txt
│   ├── idf_component.yml
│   ├── include/
│   │   └── board_config.h
│   └── wfs/
│       ├── wfs1_package_reader.h
│       └── wfs1_package_reader.cpp
├── tests/
│   ├── firmware/
│   │   └── wfs1_package_reader_test.cpp
│   ├── fixtures/
│   │   ├── wfs-v1-capabilities.json
│   │   ├── wfs-v1-golden-design.json
│   │   ├── wfs-v1-golden-image-design.json
│   │   ├── wfs-v1-golden-multi-image-design.json
│   │   ├── wfs-v1-golden.wfs
│   │   ├── wfs-v1-golden-image.wfs
│   │   └── wfs-v1-golden-multi-image.wfs
│   ├── frontend/
│   │   ├── wave-background.test.cjs
│   │   ├── wfs-capabilities.test.cjs
│   │   ├── wfs-chunk-size.test.cjs
│   │   ├── wfs-golden-package.test.cjs
│   │   ├── wfs-image-package.test.cjs
│   │   └── wfs-multi-image-package.test.cjs
│   ├── helpers/
│   │   └── wfs-exporter-harness.cjs
│   └── tools/
│       ├── generate-wfs-v1-golden.cjs
│       ├── generate-wfs-v1-golden-image.cjs
│       └── generate-wfs-v1-golden-multi-image.cjs
├── docs/
│   ├── PROJECT_HANDOFF_REPORT.md
│   └── phase0/
│       ├── BOARD_CONFIGURATION.md
│       ├── DISPLAY_BENCHMARK.md
│       ├── HARDWARE_BOOT_CHECKLIST.md
│       ├── HARDWARE_PREFLIGHT.md
│       ├── PHASE0_STATUS.md
│       ├── WFS_JSON_PARSER_DECISION.md
│       └── WFS_V1_AUDIT.md
├── long_term_vision/
│   ├── README.md
│   ├── IDEA_TEMPLATE.md
│   └── rendering/
│       ├── RENDER-001-shared-javascript-watch-face.md
│       └── FONT-001-shared-bitmap-font-assets.md
├── CMakeLists.txt
├── sdkconfig.defaults
├── dependencies.lock
├── .gitignore
└── README.md
\`\`\`

**Inventory note:** Danh sách trên phản ánh các file và thư mục đã xác nhận ở source snapshot. Khi thêm/xóa/đổi tên file, cập nhật phần inventory này. Không tự giả định một file từng được nhắc trong hội thoại vẫn còn tồn tại: ví dụ \`docs/phase0/MEMORY_BUDGET.md\` không xuất hiện trong directory listing được rà soát ở snapshot này; nếu tài liệu đó được tạo lại sau này thì thêm vào cây và cập nhật link.

## 5.1. Vai trò các file quan trọng

### Root và build

| File | Vai trò |
|---|---|
| \`README.md\` | Giới thiệu repo, build firmware, chạy frontend, link handoff và long-term vision. |
| \`CMakeLists.txt\` | Root ESP-IDF CMake project. |
| \`sdkconfig.defaults\` | Cấu hình mặc định ESP-IDF/FreeRTOS; hiện có cấu hình Arduino component và tick rate. |
| \`dependencies.lock\` | Khóa dependency graph của baseline. |
| \`.gitignore\` | Bỏ qua build artifacts và file không cần commit; không được bỏ qua lockfile. |
| \`.vscode/extensions.json\` | Gợi ý extension cho VS Code. |

### Frontend

| File | Vai trò |
|---|---|
| \`index.html\` | Entry point, layout và thứ tự nạp các script frontend. |
| \`web/app.js\` | Điều phối ứng dụng, WFS protocol, exporter \`buildWfsPackage()\`, transfer flow và các chức năng giao diện chính. |
| \`web/device-compatibility.js\` | Kiểm tra thiết kế có tương thích với capabilities/giới hạn thiết bị không; có validator CAPABILITIES runtime. |
| \`web/device-profile.js\` | Định nghĩa và kiểm tra device profile. |
| \`web/glyph-atlas.js\` | Các tiện ích liên quan glyph atlas/font ở phía web; chưa đồng nghĩa firmware đã hỗ trợ custom glyph asset. |
| \`web/watch-face-catalog.js\` | Catalog/template mặt đồng hồ, tạo object và preview. |
| \`web/template-studio.js\` | Logic Template Studio, chọn/xử lý ảnh nền và tạo thiết kế. |
| \`web/styles.css\` | CSS giao diện chính. |
| \`web/template-studio.css\` | CSS riêng Template Studio. |

### Shared contracts

| File | Vai trò |
|---|---|
| \`shared/schemas/watch-face.schema.json\` | Schema cho watch-face design version 1. |
| \`shared/schemas/watch-face-project.schema.json\` | Schema cho project/document của Watch Face Studio. |
| \`shared/schemas/device-profile.schema.json\` | Schema cho device profile. |
| \`shared/schemas/wfs-v1-capabilities.schema.json\` | Hợp đồng JSON CAPABILITIES của WFS v1. |
| \`shared/schemas/examples/\` | Ví dụ dữ liệu theo các schema; kiểm tra nội dung folder trước khi dùng. |

### Firmware hiện có

| File | Vai trò hiện tại |
|---|---|
| \`main/app_main.cpp\` | Entry point smoke test; in thông tin chip/board, đo M0/M1 heap, gọi \`initArduino()\`, sau đó suspend task. |
| \`main/include/board_config.h\` | Một nguồn cấu hình pin, kích thước màn hình, RGB565 và SPI clock ứng viên. |
| \`main/wfs/wfs1_package_reader.h\` | Khai báo WFS1 header, error enum, \`PackageView\`, hash callback và API đọc envelope. |
| \`main/wfs/wfs1_package_reader.cpp\` | Kiểm tra envelope 64 byte, header fields, CRC32, section length và payload SHA-256. |
| \`main/CMakeLists.txt\` | Đăng ký source hiện có vào ESP-IDF component; hiện mới có \`app_main.cpp\` và package reader. |
| \`main/idf_component.yml\` | Khai báo ESP-IDF target và Arduino-ESP32 component. |

### Tests và fixtures

| File/nhóm | Vai trò |
|---|---|
| \`tests/firmware/wfs1_package_reader_test.cpp\` | Host test cho C++ WFS1 envelope reader. |
| \`tests/frontend/wfs-capabilities.test.cjs\` | Test CAPABILITIES validator và schema field parity. |
| \`tests/frontend/wfs-chunk-size.test.cjs\` | Test giới hạn chunk size phía web. |
| \`tests/frontend/wfs-golden-package.test.cjs\` | Test package text-only từ exporter thật. |
| \`tests/frontend/wfs-image-package.test.cjs\` | Test package có một image asset. |
| \`tests/frontend/wfs-multi-image-package.test.cjs\` | Test package có hai image assets. |
| \`tests/frontend/wave-background.test.cjs\` | Regression test quy tắc wave khi có custom background. |
| \`tests/helpers/wfs-exporter-harness.cjs\` | Harness gọi exporter thật trong môi trường test. |
| \`tests/tools/generate-wfs-v1-golden*.cjs\` | Script tạo lại các golden fixture qua exporter/harness. |
| \`tests/fixtures/*.wfs\` | Binary golden packages dùng làm dữ liệu kiểm thử. |
| \`tests/fixtures/*design.json\` | Thiết kế nguồn tạo golden package. |
| \`tests/fixtures/wfs-v1-capabilities.json\` | CAPABILITIES JSON hợp lệ chuẩn. |

---

# 6. Firmware hiện tại — sự thật về code

## 6.1. \`main/app_main.cpp\`

Hiện tại đây là smoke test của framework, chưa phải ứng dụng đồng hồ.

Luồng hiện tại:
1. Lấy thông tin chip bằng ESP-IDF.
2. In board configuration.
3. Ghi snapshot M0 trước khi khởi tạo Arduino.
4. Gọi \`initArduino()\`.
5. Ghi snapshot M1 sau khi khởi tạo Arduino.
6. In thông báo smoke test đến M1.
7. Suspend task hiện tại, không chạy vòng lặp bận.

Các chỉ số memory được log:
- Free 8-bit heap.
- Largest 8-bit free block.
- Minimum free heap.
- Free DMA-capable heap.
- Task stack high-water mark (ESP-IDF FreeRTOS port báo byte theo comment trong source).

**Chưa có:** màn hình, BLE, Wi-Fi, NVS, filesystem, parser manifest, renderer, scheduler, power manager, menu hay watch-face runtime.

## 6.2. \`board_config.h\`

Đã có:
- Model board.
- GPIO display và BOOT.
- 240×240.
- RGB565.
- SPI clock candidate 40 MHz.
- Compile-time kiểm tra GPIO active không trùng nhau và nằm trong dải hợp lệ; MISO=-1 là chân không dùng.

Chưa chứng minh:
- Pin map có đúng với dây nối hiện tại.
- GPIO strapping an toàn.
- SPI 40 MHz ổn định.
- Display reset/init thành công.

## 6.3. \`wfs1_package_reader.*\`

Đã có:
- API nhận con trỏ dữ liệu + chiều dài; không yêu cầu input NUL-terminated.
- Kiểm tra 64-byte header.
- Magic WFS1.
- Package version và header size.
- Reserved bytes.
- Header CRC32.
- Payload length.
- Manifest/layout section length cơ bản.
- Payload SHA-256 thông qua callback được inject.
- Trả \`PackageView\` chứa con trỏ/chiều dài không sở hữu cho manifest, layout, asset data.

Không tự cấp phát full package copy. Caller phải giữ buffer package sống trong thời gian sử dụng các con trỏ trả về.

**Chưa có:**
- JSON parsing.
- Manifest semantic validation.
- Layout SHA-256 validation.
- Per-asset SHA-256.
- Asset ID uniqueness.
- Asset offset/range/overlap checks.
- Header asset count ↔ manifest asset count consistency.
- Firmware integration với BLE/filesystem/renderer.

Một envelope hợp lệ chưa có nghĩa watch-face package hợp lệ.

---

# 7. WFS v1 — hợp đồng Web và firmware

## 7.1. Luồng dữ liệu dự kiến

\`\`\`text
Watch Face Studio UI
        |
        v
Watch-face design model (JSON)
        |
        v
Schema + device compatibility validation
        |
        v
WFS1 exporter (browser)
        |
        v
WFS1 binary package
        |
        v
BLE WF transport (planned firmware)
        |
        v
Staging storage (planned)
        |
        v
Envelope + manifest + layout + asset verification
        |
        v
Inactive A/B slot (planned)
        |
        v
Renderer (planned)
        |
        v
GC9A01 display
\`\`\`

Chỉ các phần web exporter/validation, golden fixtures và C++ envelope reader đã có. Các bước firmware từ BLE trở đi chưa được tích hợp.

## 7.2. CAPABILITIES JSON

Schema: \`shared/schemas/wfs-v1-capabilities.schema.json\`.

Runtime validator: \`web/device-compatibility.js\`, hàm \`validateCapabilities()\`.

15 field bắt buộc:
\`v, upload, pid, cw, ch, cs, bw, bh, obj, assets, json, img, stage, el, wc\`.

Các điểm cần nhớ:
- \`v=1\` là version của CAPABILITIES JSON, không phải WF frame major.
- Profile hiện tại là 240×240 circle.
- Unknown keys bị từ chối.
- Zero là giá trị có ý nghĩa, không được thay bằng default rộng rãi.
- \`img=true\` yêu cầu element \`i\`, bitmap width/height dương và ít nhất một asset.
- \`img=false\` yêu cầu không có \`i\`, bitmap dimensions bằng 0, asset count bằng 0.
- \`wc=1\` yêu cầu element \`w\`.
- \`upload=true\` yêu cầu stage >=65 bytes và json >0.
- \`upload=false\` yêu cầu stage=0.

Frontend đã validate CAPABILITIES ngay khi nhận WF response 0x04 và fail-closed nếu response sai. Firmware hiện chưa có code tạo response này.

## 7.3. WF BLE frame — source audit

Frontend UUIDs:
- Service: \`f2c6b100-2f3a-4c1b-9d70-8e4a5c6b7100\`
- Control RX: \`f2c6b101-2f3a-4c1b-9d70-8e4a5c6b7100\`
- Control TX: \`f2c6b102-2f3a-4c1b-9d70-8e4a5c6b7100\`
- Data RX: \`f2c6b103-2f3a-4c1b-9d70-8e4a5c6b7100\`
- Data TX: \`f2c6b104-2f3a-4c1b-9d70-8e4a5c6b7100\`

WF frame:
- Magic bytes: \`WF\`.
- Protocol major: 1.
- Header: 16 bytes.
- Sequence: uint16 little-endian.
- Session ID: uint32 little-endian.
- Payload length: uint16 little-endian.
- Header CRC16.
- Payload ceiling của encoder: 224 bytes.
- Chunk payload có prefix 8 bytes: transfer ID uint32 + chunk index uint32.
- Dữ liệu chunk tối đa theo frontend là 216 bytes; device có thể quảng bá số nhỏ hơn.

Frontend hiện có flow HELLO/CAPABILITIES/status/transfer/verify/apply. Firmware chưa có GATT service/characteristics.

## 7.4. Các message type quan sát được

| Request → response | Ý nghĩa |
|---|---|
| 0x01 → 0x02 | HELLO / tạo session |
| 0x03 → 0x04 | CAPABILITIES |
| 0x05 → 0x06 | Device status |
| 0x07 → 0x08 | Active face / transfer status |
| 0x20 → 0x21 | RESERVE transfer |
| 0x22 → 0x23 | CHUNK / ACK |
| 0x24 → 0x25 | VERIFY |
| 0x26 → 0x27 | APPLY |

Các số trên là giao thức frontend đang dùng theo source audit; firmware phải được viết và test để khớp, không tự ý đổi wire format.

## 7.5. Stop-and-Wait và ACK

Thiết kế mục tiêu:
- Một chunk đang chờ ACK tại một thời điểm.
- Retry gửi lại đúng sequence/frame.
- Cùng sequence + cùng bytes: không ghi trùng; trả lại ACK cũ.
- Cùng sequence + bytes khác: protocol error.
- Out-of-order: yêu cầu sequence/chunk đang chờ.
- Mất ACK: retransmit.
- Retry hết: kết thúc session; active face không bị ảnh hưởng.
- ACK chỉ gửi sau khi chunk đã được ghi vào staging và được xem là đã lưu, không chỉ nằm trong RAM queue.

Frontend hiện có tối đa 3 attempts và 8 giây chờ ACK mỗi chunk. Đây là giá trị source hiện tại, chưa được đo với điện thoại và firmware thật.

**Rủi ro frontend cần giữ trong đầu:** \`waitForWfsMessage()\` hiện lưu một waiter theo response message type. Upload đang tuần tự, nhưng hai request đồng thời chờ cùng response type có thể ghi đè waiter. Không tạo concurrent requests cùng response type nếu chưa thiết kế correlation ID/sequence matching rõ ràng.

## 7.6. WFS1 package format

- Header: 64 bytes.
- Magic: WFS1.
- Version uint16 tại offset 4.
- Header size uint16 tại offset 6.
- Manifest length uint32 tại offset 8.
- Layout JSON length uint32 tại offset 12.
- Asset count uint16 tại offset 16.
- Reserved uint16 tại offset 18.
- Payload length uint32 tại offset 20.
- SHA-256 payload tại bytes 24–55.
- Header CRC32 tại offset 56, tính trên bytes 0–55.
- Reserved bytes 60–63 phải bằng 0.
- Payload order: manifest JSON → layout JSON → concatenated asset bytes.
- Image encoding hiện tại: RGB565 little-endian.

## 7.7. Manifest và asset table

Manifest do \`web/app.js\` trong \`buildWfsPackage()\` tạo, có các field:
- \`packageFormatVersion\`
- \`designId\`
- \`name\`
- \`schemaVersion\`
- \`deviceProfileId\`
- \`requiredCapabilities\`
- \`layoutSha256\`
- \`assets\`

Mỗi asset record:
- \`assetId\`
- \`mediaType\` — hiện là \`image/rgb565\`
- \`encoding\` — hiện là \`rgb565le\`
- \`width\`, \`height\`
- \`byteLength\`
- \`offset\` — tính từ đầu asset-data region, không phải đầu package.
- \`sha256\` — digest của đúng byte range asset.

Ảnh trùng có thể được deduplicate: nhiều object trong layout có thể tham chiếu cùng asset ID. Điều đó hợp lệ; asset record bị trùng ID trong manifest thì không hợp lệ.

C++ envelope reader hiện chưa kiểm tra bất kỳ semantics nào ở trên. Đây là phần việc kế tiếp.

## 7.8. Golden packages

Các file được tạo qua harness gọi exporter thật, không phải một packer độc lập tự viết để giả lập.

| Fixture | Tổng bytes | Manifest | Layout | Asset bytes | Asset count |
|---|---:|---:|---:|---:|---:|
| \`wfs-v1-golden.wfs\` | 943 | 277 | 602 | 0 | 0 |
| \`wfs-v1-golden-image.wfs\` | 1,070 | 478 | 520 | 8 | 1 |
| \`wfs-v1-golden-multi-image.wfs\` | 1,778 | 705 | 993 | 16 | 2 |

Multi-image fixture có asset thứ hai offset 8, hữu ích cho kiểm tra offset không bằng 0.

---

# 8. Vấn đề đã gặp, rủi ro hiện tại và cách xử lý

Phần này giúp AI mới không lặp lại các cuộc điều tra hoặc tự giải quyết sai vấn đề.

| Vấn đề / rủi ro | Hiện trạng và mức độ | Hướng xử lý / quyết định |
|---|---|---|
| GPIO2/DC và GPIO9/BOOT liên quan strapping | Chưa đo trên board; rủi ro phần cứng thật. | Giữ pin map provisional; kiểm tra reset levels, boot mode, download mode và nhiều lần boot trước khi chốt. |
| Flash size và partition chưa biết | Chưa có JEDEC ID/dung lượng Flash. | Trước lần flash đầu, chạy \`esptool --chip esp32c3 -p PORT flash-id\`; sau đó mới thiết kế partition. |
| SPI 40 MHz có thể không ổn định | Chỉ là giá trị cũ trong PlatformIO; chưa benchmark với driver mới. | Đo 10/20/40 MHz trên cùng board/dây/màn hình; chọn theo độ ổn định và hiệu năng, không chọn theo cảm tính. |
| Chưa chọn GC9A01 driver | esp_lcd GC9A01 2.0.4 compile/link ở nhánh riêng; chưa chạy hardware. | Giữ experiment riêng; benchmark API, callback, DMA buffer lifetime và màn hình thật trước khi merge. |
| DMA buffer ownership | Chưa có display runtime. | Quy tắc FREE → COMPOSING → IN_FLIGHT → FREE; chỉ giải phóng/reuse sau completion đã xác nhận. Timeout không chứng minh DMA đã dừng. |
| Manifest JSON chưa được parse | C++ hiện chỉ đọc envelope; chưa hiểu nội dung manifest. | Triển khai bounded parser, host tests, hash/asset validation trước khi làm BLE/storage integration. |
| Custom parser có thể có bug | Đã chọn prototype no-allocation forward-only parser nhưng chưa code. | Test kỹ UTF-8, \`\\uXXXX\`, surrogate pairs, escapes, number grammar, duplicate keys, nesting, truncation, trailing bytes. Nếu complexity/risk vượt mức chấp nhận, benchmark ArduinoJson có cap làm fallback. |
| A/B slots và staging chưa có | Chỉ là thiết kế. | Sau parser, xác định filesystem/partition, write/flush/verify/copy/verify/metadata order và power-loss recovery. |
| BLE chưa triển khai | Frontend có protocol; firmware chưa có stack/GATT. | Chọn một BLE host duy nhất; callback chỉ enqueue event/notify task, không ghi file/parse/render trong callback. |
| BLE stack init trùng | Rủi ro tương lai khi Arduino component và ESP-IDF APIs cùng tồn tại. | Chỉ có một BLE host/stack được sở hữu và khởi tạo. Kiểm tra Arduino component không tự khởi tạo BLE ngoài ý muốn. |
| Wi-Fi + BLE + TLS tiêu thụ RAM | Chưa có số liệu trên firmware mới. | Không mặc định cấm đồng thời; đo heap/largest block ở từng trạng thái và tổ hợp. Nếu không đủ headroom hoặc không ổn định, dùng chính sách tuần tự Wi-Fi rồi tắt trước khi BLE. |
| Framebuffer 240×240 tốn RAM | 115,200 bytes RGB565; không phù hợp làm mặc định trên C3. | Dùng tile/scanline buffers, đo các kích thước B1–B5; không mặc định full framebuffer. |
| Frontend schema rộng hơn khả năng upload | Schema cho phép nhiều object/property hơn compatibility validator. | Giữ distinction schema-valid vs device-upload-compatible; không mở rộng firmware limits chỉ để nhận mọi thiết kế. |
| Response waiter theo message type | Concurrent wait cùng response type có thể overwrite waiter. | Giữ request tuần tự; nếu cần concurrency phải thêm correlation và test. |
| Water wave khi có ảnh nền | Đã sửa frontend để applied custom background làm wave animation tắt trong preview/export. | Giữ regression test. Ảnh foreground hoặc ảnh mới import nhưng chưa apply không được tính là custom background active. |
| Tài liệu có nguy cơ lệch source | Report và status có thể cũ sau code commits. | Cập nhật handoff sau milestone; ghi source snapshot, commit, CI evidence; AI nhận bàn giao phải kiểm tra HEAD và diff trước khi sửa. |

## 8.1. Những điều không nên kết luận vội

- Không kết luận GPIO map an toàn vì compile-time assertion pass.
- Không kết luận 40 MHz ổn định vì legacy project từng dùng.
- Không kết luận driver nhanh vì compile thành công.
- Không kết luận BLE/Wi-Fi coexistence phải cấm hoàn toàn khi chưa đo.
- Không kết luận custom parser an toàn chỉ vì không malloc.
- Không kết luận filesystem A/B an toàn nếu chưa thử mất điện giữa các bước.
- Không kết luận watch-face renderer đã có vì frontend preview hiển thị đúng.
- Không kết luận schema hỗ trợ nghĩa là firmware đã hỗ trợ.

---

# 9. Thư viện và công nghệ

## 9.1. Đang được dùng trong main baseline

| Thành phần | Vai trò | Trạng thái |
|---|---|---|
| ESP-IDF 5.3.2 | Framework và build system chính | Đã pin, CI build pass. |
| Arduino-ESP32 3.1.2 | ESP-IDF managed component; hiện smoke test gọi \`initArduino()\` | Đã pin, CI build pass; chưa có nhiều Arduino API trong app. |
| ESP-IDF heap APIs | Đo heap trong \`app_main.cpp\` | Đang dùng. |
| FreeRTOS APIs đi cùng ESP-IDF | Suspend task và task/stack primitives | Đang dùng ở smoke test. |
| C++17 host compiler | Build package reader test trên máy CI | Đang dùng cho host test. |
| OpenSSL libcrypto (host CI) | SHA-256 callback cho host tests | Chỉ là dependency test host; không đồng nghĩa firmware link OpenSSL. |
| Node.js built-in test/runtime APIs | Chạy frontend regression tests | Đang dùng ở CI; không phải runtime trên ESP32. |

Root lockfile khóa dependency graph ESP-IDF/Arduino. Không hiểu nhầm mọi component xuất hiện trong lock đều được link vào binary.

## 9.2. Đang thử nghiệm riêng, chưa được chọn cho main

| Công nghệ | Mục đích | Trạng thái |
|---|---|---|
| \`espressif/esp_lcd_gc9a01: 2.0.4\` | GC9A01 panel driver trên ESP-IDF esp_lcd | Experiment branch compile/link pass; hardware blocked; chưa merge. |
| ESP-IDF \`esp_lcd\` / SPI panel IO | Quản lý SPI panel và color transfer | API/source đã kiểm tra trong experiment; runtime chưa kiểm chứng. |

Nhánh experiment: \`experiment/gc9a01-panel-init\`.

## 9.3. Candidate / chưa tích hợp

| Công nghệ | Vai trò có thể dùng | Lưu ý |
|---|---|---|
| NimBLE (ESP-IDF NimBLE host) | BLE GATT cho WFS transfer | Chưa pin/chọn trong main. Cần xác định một BLE host duy nhất, đo RAM và xác minh integration. |
| NVS (ESP-IDF) | Settings nhỏ, active-slot metadata, boot state | Chưa tích hợp. |
| LittleFS hoặc filesystem phù hợp ESP-IDF | Lưu face slots/staging | Chưa chọn/chốt partition; cần đánh giá wear, mount/recovery và dung lượng. |
| ArduinoJson 7 | JSON parsing fallback | Không tự động dùng. \`JsonDocument\` cấp phát động; nếu cân nhắc phải có giới hạn và đo peak heap. |
| TFT_eSPI | Driver/graphics candidate cũ | Không mang từ repo cũ. Chưa audit/đánh giá phù hợp ownership ESP-IDF SPI/DMA. |
| LovyanGFX | Driver/graphics candidate | Chưa audit với workload và framework hiện tại. |
| espp/display_drivers | GC9A01 alternative | Chưa audit đủ. |
| LVGL | UI framework nếu sau này cần UI phong phú | Không thêm chỉ vì phổ biến; chi phí RAM/độ phức tạp phải được chứng minh. |

### Nguyên tắc chọn thư viện

- Chọn thư viện dựa trên yêu cầu và số đo, không dựa vào độ nổi tiếng.
- Kiểm tra version, ESP-IDF compatibility, ESP32-C3 support, transitive dependencies, memory use, license, maintenance và API ownership.
- Không để hai thư viện cùng sở hữu SPI bus hoặc cùng init cùng một BLE host.
- Không thêm dependency chỉ để làm code trông hoàn chỉnh.
- Có thể dùng ESP-IDF native API và code project-owned nếu nó nhỏ, dễ kiểm soát và đáp ứng đúng yêu cầu.
- Giữ dependency candidate ở experiment branch cho tới khi có bằng chứng.

## 9.4. Công cụ tương lai — không phải runtime dependency

- \`lv_font_conv\`: công cụ build-time có thể chuyển font thành bitmap asset kèm glyph metrics để Web và ESP32 dùng cùng dữ liệu. Nó không tự cung cấp text renderer.
- Elk / MicroQuickJS hoặc engine JS nhỏ tương tự: chỉ là candidate nghiên cứu cho ý tưởng shared JavaScript watch-face; chưa chọn engine.
- Những công cụ trên không được thêm vào Phase 0 khi chưa có quyết định và prototype riêng.

---

# 10. Kiến trúc mục tiêu và cấu trúc firmware hướng tới

Đây là hướng tổ chức dự kiến để các AI hiểu trách nhiệm của từng khối. **Tên module/file dưới đây là đề xuất định hướng, không phải file đã tồn tại và không phải yêu cầu tạo tất cả ngay lập tức.** Chỉ tạo module khi có code thực tế cần đặt vào đó.

## 10.1. Sơ đồ subsystem

\`\`\`text
                 +-----------------------------+
                 | Watch Face Studio (Web)     |
                 | UI / Model / Compatibility  |
                 | WFS1 Export / BLE Client    |
                 +--------------+--------------+
                                |
                               BLE
                                |
                 +--------------v--------------+
                 | Firmware Application        |
                 |                             |
                 | Boot / State Coordinator    |
                 | BLE Transfer Manager        |
                 | WFS Package Validator       |
                 | Storage / Face Manager      |
                 | Renderer / Display Driver  |
                 | Time / Weather Services    |
                 | Power Manager              |
                 +--------------+--------------+
                                |
                  +-------------+-------------+
                  |                           |
             LittleFS/NVS                 GC9A01 SPI
             A/B + staging                RGB565 output
\`\`\`

## 10.2. Module responsibility — planned

| Nhóm | Trách nhiệm | File có thể xuất hiện sau này |
|---|---|---|
| Board | Pin, panel geometry, button, bus config | Giữ \`main/include/board_config.h\`; có thể thêm board-specific source nếu cần. |
| Boot | Khởi tạo hệ thống theo thứ tự, xử lý fallback và startup state | \`main/boot/boot_coordinator.*\` |
| Display driver | Khởi tạo GC9A01, gửi vùng pixel, quản lý SPI/DMA ownership | \`main/display/gc9a01_display.*\`, \`display_transport.*\` |
| Canvas/renderer | Clip, tile, scanline, compositing và scene order | \`main/render/display_canvas.*\`, \`tft_display_canvas.*\`, \`watch_face_renderer.*\` |
| WFS parser | Parse envelope, manifest, layout contract, asset metadata | Giữ \`main/wfs/wfs1_package_reader.*\`; có thể thêm \`wfs1_manifest_parser.*\`, \`wfs1_validator.*\` |
| BLE | GATT service, WF framing, session, sequence, ACK/retry | \`main/ble/wfs_ble_service.*\`, \`wfs_transfer_protocol.*\` |
| Transfer | State machine nhận chunk, ghi staging, retry/error handling | \`main/transfer/transfer_manager.*\` |
| Storage | Filesystem, staging, A/B slot, integrity và rollback | \`main/storage/face_storage.*\`, \`face_slot_manager.*\` |
| Face management | Active face, fallback face, apply/rollback | \`main/face/face_manager.*\` |
| Time | Clock source, timezone, NTP và checkpoint | \`main/services/time_service.*\` |
| Weather | Lấy và cache dữ liệu thời tiết | \`main/services/weather_service.*\` |
| Power | Sleep, idle policy, radio shutdown, wake sources | \`main/power/power_manager.*\` |
| Shared contracts | Protocol constants/schema mapping nếu thực sự dùng chung | Giữ schema trong \`shared/\`; tránh copy logic không cần thiết. |

Không cần giữ đúng mọi tên file trên. Khi triển khai, chọn tên phản ánh chức năng thật và không tách module quá nhỏ.

## 10.3. Luồng khởi động dự kiến

1. ESP-IDF app_main bắt đầu.
2. Kiểm tra board/chip và trạng thái nguồn.
3. Khởi tạo tối thiểu NVS/settings nếu cần.
4. Mount filesystem và kiểm tra active face slots.
5. Nếu face slots không hợp lệ, dùng built-in fallback độc lập filesystem.
6. Khởi tạo display driver và renderer.
7. Hiển thị boot status/face.
8. Hoàn tất boot terminal.
9. Bluetooth mặc định OFF; chỉ bật khi người dùng yêu cầu transfer hoặc có luồng tương tác rõ ràng.
10. Vào runtime/idle policy.

Đây là luồng thiết kế; thứ tự cuối cùng phải dựa trên dependency và memory measurement thực tế.

## 10.4. Luồng nhận mặt đồng hồ dự kiến

1. Người dùng yêu cầu kết nối/transfer.
2. Bật BLE và quảng bá service.
3. HELLO tạo session; gửi CAPABILITIES từ giới hạn thật của firmware.
4. Browser gửi RESERVE.
5. Firmware tạo staging file/slot và xác nhận dung lượng.
6. Browser gửi chunk theo Stop-and-Wait.
7. Callback BLE chỉ kiểm tra tối thiểu/enqueue event; task xử lý ghi staging.
8. ACK sau khi chunk được ghi theo durability policy đã định nghĩa.
9. Nhận đủ package; flush/close.
10. VERIFY envelope + manifest + layout digest + asset ranges/digests + capability constraints.
11. Chuẩn bị inactive slot; ghi/copy và verify lại.
12. Cập nhật active metadata theo cơ chế chống mất điện.
13. APPLY.
14. Đóng session và tắt BLE khi hoàn tất.
15. Nếu bất kỳ bước nào thất bại, giữ active face cũ.

## 10.5. Renderer và bộ nhớ

Hướng dự kiến:
- Không giữ full-screen RGB565 framebuffer làm mặc định.
- Render theo scanline hoặc tile.
- Các kích thước benchmark: 240×1, 240×8, 240×16, 32×32, 64×64; optional 240×32.
- Render time và SPI transfer time phải đo riêng.
- Dirty region phải vẽ lại toàn bộ vùng bị ảnh hưởng theo thứ tự layer bottom-to-top.
- Khi object di chuyển/xóa/ẩn, phải vẽ lại cả vùng cũ và vùng mới.
- Custom background phải được phục hồi đúng bên dưới các object chuyển động.
- Không reuse DMA buffer trước khi driver xác nhận transaction hoàn tất.

---

# 11. Kế hoạch thực hiện

Kế hoạch có thể thay đổi theo bằng chứng; không ép lịch ngày nếu chưa biết thời gian có board.

## 11.1. Việc kế tiếp — WFS1 Manifest Validator

Đây là việc firmware tiếp theo nên làm. Hiện mới có decision document, **chưa có parser implementation**.

Tài liệu: \`docs/phase0/WFS_JSON_PARSER_DECISION.md\`.

Đề xuất prototype:
- Parser JSON forward-only, bounded, không cấp phát heap.
- Input là byte span không NUL-terminated.
- Dùng caller-owned scratch buffer.
- Giới hạn nesting depth cố định.
- Parse top-level manifest và asset records theo luồng, không dựng DOM.
- Không parse semantics của layout object trong bước đầu.
- Dùng hash callback để xác minh layout SHA-256 và từng asset SHA-256.

### Definition of Done — chia thành 3 cổng

**Gate A — JSON syntax và text correctness**
- JSON grammar hợp lệ.
- Whitespace hợp lệ.
- Escaped strings.
- \`\\uXXXX\` và surrogate pair.
- UTF-8 hợp lệ; từ chối malformed/overlong sequences và invalid continuation.
- Duplicate required keys bị từ chối.
- Sai type, invalid number, overflow, malformed escape, truncation, trailing garbage bị từ chối.
- Nesting depth vượt giới hạn bị từ chối.

**Gate B — Manifest semantics**
- Required fields và version.
- Profile/capability consistency.
- Layout SHA-256 đúng.
- Asset count bằng header asset_count.
- Asset IDs duy nhất.
- Media type/encoding đúng contract.
- Dimensions dương và trong giới hạn.
- \`byteLength == width * height * 2\` với overflow-safe arithmetic.
- Asset offset/range nằm trong asset data region.
- Asset ranges không overlap.
- Per-asset SHA-256 đúng.
- Cho phép nhiều layout object tham chiếu cùng asset record đã deduplicate.

**Gate C — Capacity và adversarial behavior**
- Scratch quá nhỏ phải trả lỗi rõ ràng.
- Không output partial view khi parse fail.
- Không heap allocation.
- Stack/scratch size được ghi lại.
- Input lớn nhất theo negotiated limit.
- Fuzz/adversarial tests nếu khả thi.
- Golden packages text-only, one-image và multi-image đều pass.

Chỉ tích hợp vào ESP-IDF component khi cả 3 gate bắt buộc pass trên host và ESP-IDF build pass. Sau đó mới chuyển sang firmware runtime integration. Nếu parser tự viết trở nên phức tạp/khó kiểm chứng, làm prototype ArduinoJson 7 có giới hạn rõ ràng và đo memory để so sánh; không cố chấp giữ custom parser.

## 11.2. Thứ tự ưu tiên tổng thể

1. Hoàn thiện Manifest Validator và test host.
2. Cập nhật WFS audit và handoff sau khi parser hoàn thành.
3. Firmware CAPABILITIES builder từ giới hạn thực tế.
4. Chốt package/manifest/layout compatibility và error mapping.
5. Hoàn thiện hardware preflight khi board sẵn sàng: flash ID, strapping, boot, pin map.
6. Chọn display driver và SPI frequency dựa trên hardware test/benchmark.
7. Display init + basic fill + buffer benchmark.
8. Renderer cơ bản với tile/scanline, chưa animation.
9. Filesystem/partition, staging và A/B slot.
10. BLE/GATT + transfer state machine + Stop-and-Wait.
11. End-to-end web-to-device transfer và power-loss recovery.
12. Face manager + fallback + apply/rollback.
13. Timekeeping, timezone, NTP và đồng bộ.
14. Power policy, idle/sleep và radio shutdown.
15. Weather và các hiệu ứng sau khi nền tảng ổn định.

Thứ tự 5–10 có thể điều chỉnh theo dependency thực tế, nhưng không bỏ qua việc xác minh package semantics trước khi truyền và lưu dữ liệu thật.

## 11.3. Không làm vội

- Không thêm animation/wave/weather trước khi renderer cơ bản và power budget được hiểu.
- Không tối ưu DMA trước khi có baseline display measurements.
- Không chốt Wi-Fi/BLE coexistence policy trước khi có heap data.
- Không chọn partition trước khi biết flash thật và yêu cầu storage.
- Không thêm JS engine hoặc LVGL trong Phase 0.
- Không mở rộng WFS binary format tùy tiện trong lúc chưa hoàn thiện validator.
- Không chuyển cả experiment branch vào main chỉ vì build xanh.

---

# 12. Long-term vision — ý tưởng tương lai

Thư mục: \`long_term_vision/\`.

Đây là nơi lưu ý tưởng có giá trị lâu dài, không phải backlog đang triển khai.

## 12.1. RENDER-001 — Shared JavaScript watch-face source

File: \`long_term_vision/rendering/RENDER-001-shared-javascript-watch-face.md\`

Ý tưởng:
- Một nguồn logic JavaScript cho watch face có thể chạy trong browser và ESP32 thông qua runtime/adapter khác nhau.
- Mục tiêu là giảm việc phải viết hai phiên bản logic mặt đồng hồ.
- Candidate từng được nhắc: Elk, MicroQuickJS; chưa chọn engine.
- Cần nghiên cứu RAM/Flash, execution time, sandbox, API surface, deterministic behavior và cách tương tác với WFS binary assets.

Trạng thái: IDEA; HIGH importance, LOW current priority.

Không được thêm engine vào firmware hoặc thay đổi WFS v1 chỉ vì tài liệu này tồn tại.

## 12.2. FONT-001 — Shared bitmap font assets

File: \`long_term_vision/rendering/FONT-001-shared-bitmap-font-assets.md\`

Ý tưởng:
- Nghiên cứu \`lv_font_conv\` để tạo bitmap font asset có glyph metrics dùng chung giữa Web và ESP32.
- Có thể giảm sai khác font giữa browser preview và màn hình thật.
- \`lv_font_conv\` là converter/build-time tool, không phải renderer.
- Không cần tích hợp LVGL chỉ để dùng output của converter.

Trạng thái: IDEA; HIGH importance, LOW current priority.

Chưa chốt binary font format, glyph reader, text layout contract hoặc runtime integration. Không thay đổi WFS asset format trong Phase 0.

## 12.3. Watch Face Studio editor nâng cao

Ý tưởng tương lai:
- Tiến dần từ template-based editor tới free-form editor.
- Có thể thêm layer/object manipulation, alignment, resize/rotate, grouping và properties.
- Không ép firmware hỗ trợ mọi thuộc tính editor. Compatibility layer phải tiếp tục giới hạn upload theo khả năng thật của device.
- Ưu tiên trải nghiệm offline-first.

Trạng thái: định hướng sản phẩm, chưa phải Phase 0 task.

## 12.4. Reusable hardware/software cho thiết bị thứ hai

Chủ dự án có ý tưởng có thể làm thêm một đồng hồ cho em họ trong tương lai.
- Viết code dễ đọc, cấu hình board tập trung và tách phần phụ thuộc phần cứng khi có lý do.
- Không xây framework đa board hoặc multi-device abstraction sớm.
- Chỉ tổng quát hóa sau khi có thiết bị thứ hai và nhu cầu cụ thể.

## 12.5. Các ý tưởng khác

Thời tiết, đồng bộ GPS/NTP/timezone, custom background, sleep policy, low-power operation, asset/font sharing và hiệu ứng đồ họa là các hướng có thể phát triển. Chúng phải đi qua feasibility review và acceptance criteria trước khi đưa vào roadmap.

---

# 13. Các quyết định đã thống nhất và nguyên tắc không được tự ý phá

1. Repo mới xây firmware từ đầu; repo cũ chỉ tham khảo pin map.
2. ESP-IDF CMake là build system chính thức; không dùng PlatformIO trong repo mới.
3. ESP-IDF sở hữu startup; Arduino là managed component và không tự autostart.
4. ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 là baseline hiện tại; nâng version phải có experiment.
5. Pin map nằm tập trung ở \`board_config.h\`; chưa được coi là đã xác nhận điện học.
6. SPI 40 MHz là candidate, không phải giá trị đã benchmark.
7. GC9A01 driver chưa được chọn; experiment branch không tự động được merge.
8. Không dùng full-screen framebuffer làm mặc định nếu chưa có lý do và số đo.
9. WFS exporter là nguồn tạo golden packages; không dùng packer thứ hai để tạo fixture rồi gọi đó là output exporter.
10. WFS1 envelope parser và manifest semantic validator là hai phần riêng.
11. Manifest parser chưa được triển khai.
12. ACK phải phản ánh chunk đã được lưu theo durability policy, không chỉ được queue.
13. BLE callbacks không làm filesystem, parse nặng, render hoặc blocking work.
14. Chỉ có một BLE host/stack được init và sở hữu.
15. Bluetooth phải OFF sau boot terminal; chỉ bật khi có nhu cầu rõ ràng.
16. Active face không được thay đổi trước khi package mới được xác minh và lưu an toàn.
17. A/B slot và fallback là thiết kế mục tiêu, chưa phải implementation.
18. Không kết luận Wi-Fi/BLE phải loại trừ nhau trước khi đo RAM.
19. Wave animation tắt khi custom background image đã được apply; ảnh foreground hoặc import chưa apply không kích hoạt quy tắc này.
20. Ý tưởng trong long_term_vision không tự động được phép triển khai.
21. Không tuyên bố phần cứng đã test nếu không có bằng chứng thực tế.

---

# 14. Verification evidence đã ghi nhận

Các run ID sau là bằng chứng lịch sử được ghi trong status/audit. Trước khi kết luận đây là kết quả mới nhất, hãy mở GitHub Actions để xem các run mới hơn.

| Hạng mục | Evidence được ghi nhận | Giới hạn |
|---|---|---|
| Framework + board config compile | Run 46166188622 | CI compile/link; không phải board boot. |
| GC9A01 experiment locked build | Run 46168117108 | Experiment branch; không phải screen test. |
| GC9A01 probe compile/link | Run 46168744280 | Probe disabled by default; chưa chạy trên hardware. |
| Main dependency lock build | Run 46169467067 | Locked CI build. |
| CAPABILITIES frontend validator | Run 46213185646 | Frontend tests. |
| Golden package frontend tests | Run 46214696871 | Frontend exporter regression. |
| C++ WFS1 envelope reader host tests | Run 46214942998 | Host tests, không phải ESP32 runtime. |
| ESP-IDF build có envelope reader | Run 46214942919 | CI compile/link; parser semantic chưa có. |

Trạng thái tổng quát theo bằng chứng được ghi nhận:
- Frontend CAPABILITIES contract: IMPLEMENTED + frontend tests.
- Golden package fixtures: IMPLEMENTED + frontend tests.
- C++ envelope reader: IMPLEMENTED + host tests + ESP-IDF build.
- app_main smoke test: IMPLEMENTED + CI build; hardware boot chưa kiểm tra.
- board_config: IMPLEMENTED + CI build; pin electrical validation chưa xong.
- GC9A01 probe: isolated compile/link pass; hardware blocked.
- Manifest semantic parser: NOT IMPLEMENTED.
- BLE, filesystem, renderer, power management: NOT IMPLEMENTED.

---

# 15. Handoff prompt cho AI tiếp nhận

Có thể copy nguyên phần dưới đây khi gửi hồ sơ cho AI khác:

> Bạn đang tham gia dự án ESP32-C3 Smart Watch + Watch Face Studio. Hãy đọc toàn bộ \`docs/PROJECT_HANDOFF_REPORT.md\`, sau đó kiểm tra source code và các tài liệu kỹ thuật được liên kết trong branch hiện tại.
>
> Đây là repository firmware mới được xây dựng từ đầu. Repository cũ \`esp32_very_simple_smart_watch\` chỉ là tài liệu tham khảo pin map; không sao chép firmware, PlatformIO setup hoặc thư viện cũ sang đây.
>
> Build system chính thức là ESP-IDF CMake. Baseline hiện tại là ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 managed component. Đừng tự ý chuyển sang PlatformIO hoặc nâng framework nếu chưa có lý do và experiment.
>
> Dự án đang ở Phase 0, chưa phải đồng hồ hoàn chỉnh. Firmware hiện mới có app_main smoke test, board_config và WFS1 envelope reader. BLE, storage, manifest semantic parser, renderer, display runtime, time/weather và power management chưa được tích hợp.
>
> Nhiệm vụ kế tiếp được ưu tiên là triển khai WFS1 Manifest Validator bounded/no-allocation theo \`docs/phase0/WFS_JSON_PARSER_DECISION.md\`, kiểm tra đầy đủ JSON syntax/Unicode/UTF-8/duplicate keys/depth/capacity, manifest fields, layout hash, asset bounds và asset hashes. Chia test thành syntax correctness, semantic correctness và adversarial/capacity gates. Nếu custom parser trở nên quá phức tạp hoặc khó kiểm chứng, hãy benchmark ArduinoJson 7 với memory cap làm fallback; không cố chấp với một lựa chọn.
>
> Không nhầm compile/link pass với hardware pass. Không khẳng định GPIO2/GPIO9 an toàn, SPI 40 MHz ổn định, driver đã chạy, Flash size đã biết hoặc partition đã chốt. Chủ dự án hiện chưa có board để test; tiếp tục host-side tests và CI cho các việc không phụ thuộc hardware. Trước lần flash đầu tiên, nhắc chủ dự án chạy \`esptool --chip esp32c3 -p PORT flash-id\`.
>
> Không tự ý cấm Wi-Fi và BLE hoạt động cùng lúc khi chưa có heap measurements. Không init hai BLE host. BLE callback phải ngắn, chỉ enqueue/notify; xử lý file/parse/render ở task phù hợp. Không dùng full-screen framebuffer 240×240 làm mặc định. Không reuse DMA buffer trước completion.
>
> Giữ active face an toàn: staging → verify → inactive slot → verify destination → update metadata → apply. Fallback face phải độc lập với filesystem. Chưa có storage implementation nên không tuyên bố A/B/power-loss safety đã xong.
>
> Làm việc theo từng bước nhỏ. Trước khi sửa, kiểm tra HEAD và source hiện tại. Sau mỗi bước, chạy test/build, review lại diff, sửa lỗi và chạy lại. Ghi rõ PASS/FAIL/INCOMPLETE/BLOCKED. Giải thích quyết định bằng ngôn ngữ dễ hiểu và chỉ tạo abstraction/file khi có lý do thật.
>
> Chủ động phản biện các đề xuất chưa có bằng chứng. Không đồng ý chỉ để làm hài lòng người dùng. Không over-engineer. Cập nhật handoff report sau các milestone có ý nghĩa, kèm source snapshot/commit và test evidence.

---

# 16. Chính sách cập nhật hồ sơ này

File này cần được duy trì khi dự án thay đổi đáng kể, không phải cập nhật từng giây.

Cập nhật sau các mốc:
- Thêm hoặc xóa subsystem/file quan trọng.
- Hoàn thành parser hoặc thay đổi WFS contract.
- Chọn/loại driver màn hình.
- Thêm BLE, storage, renderer, power hoặc service runtime.
- Thay đổi dependency/framework.
- Có hardware test hoặc benchmark mới.
- Có quyết định kiến trúc mới.
- Thêm/đổi trạng thái long-term idea.
- Có phát hiện bug/risk mới ảnh hưởng roadmap.

Mỗi lần cập nhật:
1. Kiểm tra branch HEAD.
2. Kiểm tra source và tài liệu có liên quan.
3. Cập nhật trạng thái và file inventory.
4. Ghi rõ điều gì đã triển khai, điều gì chỉ mới thiết kế, điều gì đã kiểm chứng.
5. Thêm commit/test run link khi có.
6. Nếu code đã đổi nhưng report chưa được cập nhật, ghi rõ report có thể stale; AI tiếp nhận phải ưu tiên source mới nhất.

**Không cố làm báo cáo dài hơn chỉ để dài.** Bổ sung chi tiết khi nó giúp AI tránh hiểu sai, tránh lặp điều tra, hoặc đưa ra quyết định kỹ thuật chính xác hơn.