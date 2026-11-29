# Archived Project Handoff History — 2026-11-29

> Historical implementation notes preserved when the active handoff was reduced to a concise snapshot. This archive may contain superseded plans and statuses; it is not authoritative. For current architecture and decisions, read [Project Technical Handbook](../README.md). For current implementation status, read [Project Handoff Report](../PROJECT_HANDOFF_REPORT.md). Always verify the current branch and source before acting.

---

# PROJECT HANDOFF — ESP32-C3 SMART WATCH + WATCH FACE STUDIO

> **Mục đích:** Hồ sơ bàn giao tổng hợp để một AI khác, reviewer hoặc contributor có thể hiểu dự án mà không phải đoán ngữ cảnh từ các cuộc trò chuyện cũ.
>
> **Ngôn ngữ:** Tiếng Việt. Giữ nguyên tên API, symbol, file, giao thức và thuật ngữ kỹ thuật bằng tiếng Anh khi cần.
>
> **Repository:** `Quan285001/esp32_c3_very_simple_smart_watch.`
>
> **Branch đang phát triển:** `firmware/phase0-foundation`
>
> **Ngày rà soát nội dung:** 2026-11-29 (cập nhật rendering parity)
>
> **Source snapshot code mới nhất được rà soát:** có bao gồm các commit hardening POSIX writer `b1ad207`, `0a6ba37`, `0be729e`; các cập nhật tài liệu tiếp theo được ghi riêng ở các mục audit.
>
> **Trạng thái sản phẩm:** Đang ở Phase 0 — nền móng, kiểm tra giao thức và xác minh ràng buộc. Đây chưa phải firmware của một chiếc đồng hồ hoàn chỉnh.
>
> **Cảnh báo:** Hồ sơ này là snapshot bàn giao và không thay thế source code, tài liệu chuyên sâu, test logs hoặc kết quả đo phần cứng. [Project Technical Handbook](README.md) là điểm vào kiến trúc và điều hướng tổng thể; [Rendering Engineering Reference](handbook/RENDERING.md) giữ yêu cầu parity chi tiết. Nếu có mâu thuẫn, ưu tiên source hiện tại, test mới nhất và quyết định kỹ thuật mới hơn; sau đó cập nhật tài liệu liên quan.

---

# 0. Cách AI tiếp nhận dự án

Đây là phần quan trọng nhất nếu AI mới được giao tiếp tục dự án.

## 0.1. Đọc theo thứ tự

1. `README.md` — mục tiêu, build system và điểm truy cập tài liệu.
2. `docs/README.md` — Project Technical Handbook: bản đồ kiến trúc, cấu trúc repository, luồng dữ liệu, trạng thái và hướng dẫn reviewer.
3. `docs/handbook/RENDERING.md` — Rendering Specification & Engineering Plan chi tiết, gồm parity contract và roadmap R0–R6.
4. File này — snapshot bàn giao về hiện trạng, mục tiêu, vấn đề, bằng chứng và kế hoạch.
5. `docs/phase0/PHASE0_STATUS.md` — trạng thái Phase 0 và bằng chứng CI.
6. `docs/phase0/WFS_V1_AUDIT.md` — hợp đồng WFS v1 được soi từ frontend.
7. `docs/phase0/WFS_JSON_PARSER_DECISION.md` — quyết định thử nghiệm parser manifest.
8. `docs/phase0/STORAGE_DESIGN.md` — hợp đồng thiết kế staging, A/B slot, metadata và phục hồi (chưa phải code triển khai).
9. `docs/phase0/DISPLAY_BENCHMARK.md` — kế hoạch chọn driver, buffer và benchmark màn hình.
10. `docs/phase0/BOARD_CONFIGURATION.md`, `HARDWARE_PREFLIGHT.md`, `HARDWARE_BOOT_CHECKLIST.md` — cấu hình và kiểm tra phần cứng.
11. Đọc source thực tế trước khi sửa: đặc biệt `main/app_main.cpp`, `main/wfs/wfs1_package_reader.*`, `web/app.js`, `web/device-compatibility.js`.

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
  `esptool --chip esp32c3 -p PORT flash-id`
  để xác định dung lượng Flash thực tế. Người dùng hiện chưa có board sẵn để làm việc này.

## 0.5. Cập nhật mới nhất — NVS active-face metadata

Snapshot cập nhật ngày 2026-11-29:

- Portable two-copy state machine đã có trong `main/storage/active_face_metadata_store.*`: đọc hai bản, chọn generation hợp lệ mới nhất, ghi bản không được chọn, commit, đọc lại và giải mã xác minh.
- Codec metadata cố định 308 byte đã được kiểm thử host; không ghi trực tiếp C++ struct vào NVS.
- Adapter ESP-IDF nằm tại `main/storage/nvs_active_face_metadata_backend.*`. Namespace/key dự kiến dùng là `watch_face` / `face0` / `face1`.
- Adapter chỉ nhận handle do application mở sẵn; không tự gọi `nvs_flash_init()`, không tự erase NVS và không tự đóng handle.
- Đọc blob dùng truy vấn kích thước trước; chỉ `ESP_ERR_NVS_NOT_FOUND` được xem là key chưa tồn tại. Ghi giới hạn đúng 308 byte, gọi `nvs_set_blob()` rồi `nvs_commit()`; state machine thực hiện read-back verification.
- Nếu thao tác ghi hoặc commit lỗi, adapter instance bị khóa để tránh tiếp tục dùng trạng thái không chắc chắn. Application phải đóng handle, mở lại namespace và tạo backend/store mới trước khi retry.
- Host test mới có NVS stub để kiểm tra ánh xạ hai key, missing key, oversized blob không bị copy, lỗi đọc/ghi/commit và trường hợp commit báo lỗi nhưng dữ liệu có thể đã tồn tại sau khi mở handle mới. Test tích hợp còn chạy state machine hai bản qua adapter thật, gồm ghi luân phiên, fallback khi bản mới hỏng và mở handle mới để phục hồi sau commit error; strict + ASan/UBSan PASS ở [run 46269967377](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269967377).
- Host strict + ASan/UBSan CI đã PASS trong [run 46269615876](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269615876). ESP-IDF 5.3.2 compile/link build đã PASS trong [run 46269606456](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269606456). Đây không phải bằng chứng runtime, lưu flash thực tế hoặc khả năng chịu mất điện.
- NVS session helper `main/storage/nvs_metadata_session.*` hiện đã có: gọi `nvs_flash_init()` một lần cho mỗi session object, mở namespace, quản lý handle và nối load/save với two-copy store. Helper đã được gọi từ `app_main()` sau Arduino initialization để load metadata ở chế độ không ghi; không tạo record mặc định và không erase NVS. Host strict + ASan/UBSan PASS ở [run 46271967156](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46271967156); ESP-IDF 5.3.2 compile/link PASS ở [run 46271821872](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46271821872). Chưa có kiểm thử flash vật lý, mất điện, wear/fragmentation hoặc phần cứng. Không được coi đây là bằng chứng power-loss safety của NVS.

## 0.6. NVS session lifecycle — cập nhật mới nhất

- `main/storage/nvs_metadata_session.*` là lớp sở hữu handle namespace NVS và kết nối NVS backend với two-copy metadata store.
- `begin()` gọi `nvs_flash_init()` một lần trên mỗi session object, sau đó mở namespace `watch_face`.
- `ESP_ERR_NVS_NO_FREE_PAGES` và `ESP_ERR_NVS_NEW_VERSION_FOUND` được báo thành trạng thái cần phục hồi. Không tự động erase/format.
- Nếu namespace open thất bại sau khi NVS init thành công, có thể gọi lại `begin()` để thử open mà không chạy init lần nữa.
- Nếu write/commit khiến backend không còn usable, session đóng và mở lại namespace trước khi trả lỗi gốc. Caller vẫn phải coi thao tác save là thất bại.
- `app_main()` đã gọi session sau Arduino initialization để load metadata read-only; không tạo record mặc định và không erase NVS. ESP-IDF 5.3.2 compile/link cho boot integration PASS: [46272961497](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46272961497).
- Host strict + ASan/UBSan cho session và kiểm tra không tự động erase trên hai trạng thái recovery PASS: [46272907094](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46272907094). ESP-IDF build trước đó cho session PASS: [46271821872](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46271821872).
- LittleFS volume mount ownership tests strict + ASan/UBSan PASS: [46273339955](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46273339955). Chỉ kiểm tra adapter bằng stub; chưa mount flash vật lý.
- LittleFS 1.23.3 VFS source audit xác nhận `pread`, `pwrite`, `fsync`, `fcntl(F_GETFL)` và `fstat` (nếu `CONFIG_LITTLEFS_USE_ONLY_HASH=n`, mặc định). Vì vậy có thể tái sử dụng POSIX package reader/writer hiện tại trên descriptor từ LittleFS VFS, tránh tạo bản sao code I/O.
- Chưa kiểm tra NVS/LittleFS trên flash vật lý, tình huống mất điện, wear/fragmentation hoặc khả năng chịu lỗi thực tế.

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

- Repository mới: `Quan285001/esp32_c3_very_simple_smart_watch.`
- Branch làm việc: `firmware/phase0-foundation`
- Firmware trong repository này được xây dựng từ đầu.

## 2.2. Repository cũ — chỉ là tài liệu tham khảo phần cứng

Repository cũ:
`Quan285001/esp32_very_simple_smart_watch.`

Quy tắc bắt buộc:

- Không sao chép firmware cũ sang repo mới.
- Không lấy kiến trúc firmware cũ làm nền tảng mặc định.
- Không mang PlatformIO, TFT_eSPI, ArduinoJson, patch script, partition hay các cài đặt build cũ sang repo mới một cách máy móc.
- Chỉ dùng `platformio.ini` cũ để tham khảo sơ đồ chân/phần cứng đã từng sử dụng.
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
| SPI MISO | Không dùng, `-1` |
| SPI CS | GPIO7 |
| Display DC | GPIO2 |
| Display RESET | GPIO3 |
| BOOT button | GPIO9 |
| SPI clock | 40 MHz là giá trị cũ để thử nghiệm, chưa được xác nhận trên driver mới |
| Flash | Chưa đo dung lượng thực tế |
| PSRAM | Không có/không giả định |

Các chân đang được gom trong `main/include/board_config.h`. Giá trị trong file vẫn mang tính tạm thời cho đến khi xác nhận bo mạch, dây nối và mức logic lúc reset.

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

Không được tự chốt partition hoặc flash-size trước khi có `flash-id` và tính toán dung lượng thực tế. Trước lần flash đầu tiên, nhắc người dùng chạy:

```bash
esptool --chip esp32c3 -p PORT flash-id
```

Sau đó mới xác định flash-size, partition layout và dung lượng lưu trữ có thể sử dụng.

---

# 4. Build system và môi trường phát triển

## 4.1. Build system chính thức của repo mới

**ESP-IDF CMake là build system duy nhất của repository mới.**

Các file hiện tại:
- Root `CMakeLists.txt`: nạp ESP-IDF project CMake.
- `main/CMakeLists.txt`: đăng ký component và source firmware.
- `main/idf_component.yml`: khai báo component dependency.
- `sdkconfig.defaults`: cấu hình mặc định.
- `dependencies.lock`: khóa dependency graph đã resolve.

Lệnh build:
```bash
. "$IDF_PATH/export.sh"
idf.py set-target esp32c3
idf.py build
```

PlatformIO không phải build system của repo mới. Không thêm `platformio.ini` vào repo mới chỉ để định nghĩa chân GPIO; phần đó thuộc `board_config.h`.

## 4.2. Framework baseline

- ESP-IDF 5.3.2.
- Arduino-ESP32 3.1.2 dưới dạng managed ESP-IDF component.
- ESP-IDF `app_main()` kiểm soát startup.
- Arduino autostart bị tắt.
- `initArduino()` được gọi rõ ràng trong smoke test.
- CI dùng container `espressif/idf:v5.3.2`.

Đây là baseline có thể build lặp lại, không phải cam kết không bao giờ nâng version. Nâng framework phải làm theo nhánh/experiment riêng, khóa dependency, build và regression test.

## 4.3. CI hiện có

| Workflow | File | Nhiệm vụ |
|---|---|---|
| Firmware build | `.github/workflows/firmware-build.yml` | Build ESP32-C3 bằng ESP-IDF 5.3.2 và in dependency lock. |
| Firmware host tests | `.github/workflows/firmware-host-tests.yml` | Compile C++17 host tests với strict warnings và OpenSSL. |
| Frontend tests | `.github/workflows/frontend-tests.yml` | Chạy test JavaScript/frontend. |

Các workflow chỉ kiểm tra những gì được cấu hình trong job. CI xanh không thay thế hardware test.

## 4.4. Dependency lock

Root `dependencies.lock` được commit, chứa dependency graph của main baseline. Tài liệu status từng ghi nhận 26 component entries. GC9A01 experiment có lock riêng vì dependency graph khác.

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

```text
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
```

**Inventory note:** Danh sách trên phản ánh các file và thư mục đã xác nhận ở source snapshot. Khi thêm/xóa/đổi tên file, cập nhật phần inventory này. Không tự giả định một file từng được nhắc trong hội thoại vẫn còn tồn tại: ví dụ `docs/phase0/MEMORY_BUDGET.md` không xuất hiện trong directory listing được rà soát ở snapshot này; nếu tài liệu đó được tạo lại sau này thì thêm vào cây và cập nhật link.

## 5. Cấu trúc repository hiện tại

Danh sách dưới đây là **đường dẫn trực tiếp tới từng file** trên branch `firmware/phase0-foundation`. Liên kết giúp điều hướng tới source gốc khi người đọc hoặc công cụ AI có khả năng truy cập GitHub. Lưu ý: môi trường Meta/Gemini hiện tại của dự án không mở trực tiếp được URL GitHub; khi nhờ họ review, cần gửi nội dung file hoặc review bundle đính kèm. Link dùng branch thay vì commit cố định nên sẽ trỏ tới phiên bản mới nhất trên branch này sau các lần cập nhật.

**Quy tắc đọc:** mô tả vai trò trong bảng chỉ là chỉ dẫn nhanh. Khi review code, hãy mở file và kiểm tra commit/branch mới nhất; không coi mô tả ở đây là thay thế source.

### Root và cấu hình build

| File (mở source) | Vai trò |
|---|---|
| [`.gitignore`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/.gitignore) | Quy tắc loại trừ file/build artifacts; dependencies.lock được giữ trong Git. |
| [`CMakeLists.txt`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/CMakeLists.txt) | Root ESP-IDF CMake project. |
| [`README.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/README.md) | Giới thiệu repo, cách build/chạy frontend và liên kết tài liệu. |
| [`dependencies.lock`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/dependencies.lock) | Khóa phiên bản dependency đã resolve; không đồng nghĩa mọi component đều được firmware sử dụng. |
| [`index.html`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/index.html) | Entry point của Watch Face Studio. |
| [`sdkconfig.defaults`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/sdkconfig.defaults) | Cấu hình mặc định ESP-IDF và FreeRTOS. |
| [`.vscode/extensions.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/.vscode/extensions.json) | Danh sách extension VS Code gợi ý. |

### GitHub Actions

| File (mở source) | Vai trò |
|---|---|
| [`.github/workflows/firmware-build.yml`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/.github/workflows/firmware-build.yml) | CI build firmware ESP-IDF. |
| [`.github/workflows/firmware-host-tests.yml`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/.github/workflows/firmware-host-tests.yml) | CI biên dịch/chạy C++ host tests. |
| [`.github/workflows/frontend-tests.yml`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/.github/workflows/frontend-tests.yml) | CI kiểm thử frontend. |

### Tài liệu dự án và Phase 0

| File (mở source) | Vai trò |
|---|---|
| [`docs/PROJECT_HANDOFF_REPORT.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/docs/PROJECT_HANDOFF_REPORT.md) | Báo cáo bàn giao tổng thể; file hiện tại. |
| [`docs/phase0/BOARD_CONFIGURATION.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/docs/phase0/BOARD_CONFIGURATION.md) | Cấu hình board, pin map và các giả định phần cứng. |
| [`docs/phase0/DISPLAY_BENCHMARK.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/docs/phase0/DISPLAY_BENCHMARK.md) | Kế hoạch benchmark driver, SPI, DMA và dựng hình. |
| [`docs/phase0/HARDWARE_BOOT_CHECKLIST.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/docs/phase0/HARDWARE_BOOT_CHECKLIST.md) | Checklist kiểm tra boot và chân strapping. |
| [`docs/phase0/HARDWARE_PREFLIGHT.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/docs/phase0/HARDWARE_PREFLIGHT.md) | Các bước preflight phần cứng, chip và flash trước khi nạp. |
| [`docs/phase0/PHASE0_STATUS.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/docs/phase0/PHASE0_STATUS.md) | Tiến độ, bằng chứng kiểm thử và các phần còn bị chặn của Phase 0. |
| [`docs/phase0/WFS_JSON_PARSER_DECISION.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/docs/phase0/WFS_JSON_PARSER_DECISION.md) | Quyết định thiết kế và các gate của JSON parser. |
| [`docs/phase0/WFS_V1_AUDIT.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/docs/phase0/WFS_V1_AUDIT.md) | Audit hợp đồng WFS v1 giữa exporter và firmware. |

### Kế hoạch dài hạn

| File (mở source) | Vai trò |
|---|---|
| [`long_term_vision/IDEA_TEMPLATE.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/long_term_vision/IDEA_TEMPLATE.md) | Mẫu ghi nhận ý tưởng dài hạn. |
| [`long_term_vision/README.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/long_term_vision/README.md) | Chỉ mục và quy tắc quản lý ý tưởng dài hạn. |
| [`long_term_vision/rendering/FONT-001-shared-bitmap-font-assets.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/long_term_vision/rendering/FONT-001-shared-bitmap-font-assets.md) | Ý tưởng chia sẻ bitmap font asset giữa web và firmware. |
| [`long_term_vision/rendering/RENDER-001-shared-javascript-watch-face.md`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/long_term_vision/rendering/RENDER-001-shared-javascript-watch-face.md) | Ý tưởng nghiên cứu dùng chung JavaScript watch-face logic. |

### Firmware

| File (mở source) | Vai trò |
|---|---|
| [`main/CMakeLists.txt`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/CMakeLists.txt) | Đăng ký các source file thuộc ESP-IDF component; hiện gồm app_main, package reader, JSON syntax validator, manifest validator và layout structural validator. |
| [`main/app_main.cpp`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/app_main.cpp) | Entry point smoke test; đo M0/M1, init Arduino và log board. |
| [`main/idf_component.yml`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/idf_component.yml) | Khai báo component dependency trực tiếp của firmware. |
| [`main/include/board_config.h`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/include/board_config.h) | Cấu hình tập trung chân GPIO, màn hình, pixel format và SPI clock. |
| [`main/wfs/wfs1_json_validator.cpp`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_json_validator.cpp) | Bộ kiểm tra cú pháp JSON không cấp phát động, có giới hạn độ sâu. |
| [`main/wfs/wfs1_json_validator.h`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_json_validator.h) | API, kiểu lỗi và kết quả của JSON syntax validator. |
| [`main/wfs/wfs1_package_reader.cpp`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_package_reader.cpp) | Đọc/kiểm tra WFS1 envelope 64 byte và tạo PackageView. |
| [`main/wfs/wfs1_package_reader.h`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_package_reader.h) | Khai báo package header, PackageView, hash callback và API reader. |
| [`main/wfs/wfs1_manifest_validator.cpp`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_manifest_validator.cpp) | Kiểm tra ngữ nghĩa manifest, hash layout/asset, giới hạn và vùng dữ liệu asset. |
| [`main/wfs/wfs1_manifest_validator.h`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_manifest_validator.h) | API, limits, asset views và caller-owned scratch cho manifest validator. |
| [`main/wfs/wfs1_layout_validator.cpp`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_layout_validator.cpp) | Kiểm tra cấu trúc layout, object types, transform, asset references và capability parity. |
| [`main/wfs/wfs1_layout_validator.h`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_layout_validator.h) | API, limits, object views và caller-owned workspace cho layout validator. |

### Shared schemas

| File (mở source) | Vai trò |
|---|---|
| [`shared/schemas/device-profile.schema.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/shared/schemas/device-profile.schema.json) | JSON Schema cho device profile. |
| [`shared/schemas/examples/minimal-watch-face-project-v1.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/shared/schemas/examples/minimal-watch-face-project-v1.json) | Ví dụ project Watch Face Studio tối giản. |
| [`shared/schemas/examples/minimal-watch-face-v1.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/shared/schemas/examples/minimal-watch-face-v1.json) | Ví dụ watch-face design tối giản. |
| [`shared/schemas/watch-face-project.schema.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/shared/schemas/watch-face-project.schema.json) | Schema cho project/document của Watch Face Studio. |
| [`shared/schemas/watch-face.schema.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/shared/schemas/watch-face.schema.json) | Schema cho watch-face design. |
| [`shared/schemas/wfs-v1-capabilities.schema.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/shared/schemas/wfs-v1-capabilities.schema.json) | Schema CAPABILITIES JSON của WFS v1. |

### Frontend

| File (mở source) | Vai trò |
|---|---|
| [`web/app.js`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/web/app.js) | Điều phối UI, WFS protocol, exporter buildWfsPackage() và luồng transfer. |
| [`web/device-compatibility.js`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/web/device-compatibility.js) | Kiểm tra device capabilities và compatibility; có validateCapabilities(). |
| [`web/device-profile.js`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/web/device-profile.js) | Định nghĩa và kiểm tra device profile. |
| [`web/glyph-atlas.js`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/web/glyph-atlas.js) | Tiện ích glyph atlas/font phía web; chưa được firmware runtime sử dụng. |
| [`web/styles.css`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/web/styles.css) | CSS giao diện chính. |
| [`web/template-studio.css`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/web/template-studio.css) | CSS cho Template Studio. |
| [`web/template-studio.js`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/web/template-studio.js) | Logic Template Studio và xử lý thiết kế/ảnh. |
| [`web/watch-face-catalog.js`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/web/watch-face-catalog.js) | Catalog template, tạo object và preview mặt đồng hồ. |

### Firmware host tests

| File (mở source) | Vai trò |
|---|---|
| [`tests/firmware/wfs1_json_validator_test.cpp`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/firmware/wfs1_json_validator_test.cpp) | Kiểm thử cú pháp JSON, UTF-8, escape, số và giới hạn nesting. |
| [`tests/firmware/wfs1_package_reader_test.cpp`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/firmware/wfs1_package_reader_test.cpp) | Kiểm thử WFS1 envelope bằng golden packages và dữ liệu lỗi. |
| [`tests/firmware/wfs1_manifest_validator_test.cpp`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/firmware/wfs1_manifest_validator_test.cpp) | Kiểm thử manifest, asset metadata, hash, offset và dữ liệu lỗi. |
| [`tests/firmware/wfs1_layout_validator_test.cpp`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/firmware/wfs1_layout_validator_test.cpp) | Kiểm thử layout, object types, transform, asset references và sanitizer. |

### Frontend tests, helpers và fixture generators

| File (mở source) | Vai trò |
|---|---|
| [`tests/frontend/wave-background.test.cjs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/frontend/wave-background.test.cjs) | Regression test quy tắc wave khi có custom background. |
| [`tests/frontend/wfs-capabilities.test.cjs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/frontend/wfs-capabilities.test.cjs) | Test CAPABILITIES validator và parity với schema. |
| [`tests/frontend/wfs-chunk-size.test.cjs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/frontend/wfs-chunk-size.test.cjs) | Test giới hạn chunk size phía frontend. |
| [`tests/frontend/wfs-golden-package.test.cjs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/frontend/wfs-golden-package.test.cjs) | Test package không có image từ exporter thật. |
| [`tests/frontend/wfs-image-package.test.cjs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/frontend/wfs-image-package.test.cjs) | Test package có một image asset. |
| [`tests/frontend/wfs-multi-image-package.test.cjs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/frontend/wfs-multi-image-package.test.cjs) | Test package có nhiều image assets. |
| [`tests/helpers/wfs-exporter-harness.cjs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/helpers/wfs-exporter-harness.cjs) | Harness chạy exporter trong môi trường test. |
| [`tests/tools/generate-wfs-v1-golden-image.cjs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/tools/generate-wfs-v1-golden-image.cjs) | Tạo lại golden fixture một image qua exporter/harness. |
| [`tests/tools/generate-wfs-v1-golden-multi-image.cjs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/tools/generate-wfs-v1-golden-multi-image.cjs) | Tạo lại golden fixture nhiều image qua exporter/harness. |
| [`tests/tools/generate-wfs-v1-golden.cjs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/tools/generate-wfs-v1-golden.cjs) | Tạo lại golden fixture không image qua exporter/harness. |

### Test fixtures

| File (mở source) | Vai trò |
|---|---|
| [`tests/fixtures/wfs-v1-capabilities.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/fixtures/wfs-v1-capabilities.json) | CAPABILITIES JSON hợp lệ chuẩn. |
| [`tests/fixtures/wfs-v1-golden-design.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/fixtures/wfs-v1-golden-design.json) | Thiết kế nguồn cho golden package không image. |
| [`tests/fixtures/wfs-v1-golden-image-design.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/fixtures/wfs-v1-golden-image-design.json) | Thiết kế nguồn cho golden package một image. |
| [`tests/fixtures/wfs-v1-golden-image.wfs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/fixtures/wfs-v1-golden-image.wfs) | Binary golden package một image. |
| [`tests/fixtures/wfs-v1-golden-multi-image-design.json`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/fixtures/wfs-v1-golden-multi-image-design.json) | Thiết kế nguồn cho golden package nhiều image. |
| [`tests/fixtures/wfs-v1-golden-multi-image.wfs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/fixtures/wfs-v1-golden-multi-image.wfs) | Binary golden package nhiều image. |
| [`tests/fixtures/wfs-v1-golden.wfs`](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/fixtures/wfs-v1-golden.wfs) | Binary golden package không image. |

**Kiểm kê mới nhất:** 69 file được Git track tại branch snapshot đã kiểm tra bằng recursive Git tree. Các file binary `.wfs` cũng có liên kết riêng; nếu giao diện GitHub không hiển thị nội dung nhị phân, tải file hoặc dùng fixture trong host tests để kiểm tra.

---

# 6. Firmware hiện tại — sự thật về code

## 6.1. `main/app_main.cpp`

Hiện tại đây là smoke test của framework, chưa phải ứng dụng đồng hồ.

Luồng hiện tại:
1. Lấy thông tin chip bằng ESP-IDF.
2. In board configuration.
3. Ghi snapshot M0 trước khi khởi tạo Arduino.
4. Gọi `initArduino()`.
5. Ghi snapshot M1 sau khi khởi tạo Arduino.
6. In thông báo smoke test đến M1.
7. Suspend task hiện tại, không chạy vòng lặp bận.

Các chỉ số memory được log:
- Free 8-bit heap.
- Largest 8-bit free block.
- Minimum free heap.
- Free DMA-capable heap.
- Task stack high-water mark (ESP-IDF FreeRTOS port báo byte theo comment trong source).

**Chưa có runtime tích hợp:** màn hình, BLE, Wi-Fi, NVS initialization/metadata session, filesystem lifecycle, renderer, scheduler, power manager, menu hay watch-face runtime. Lưu ý: NVS metadata backend source đã được triển khai và build-tested; nó chưa được gọi từ app_main.

## 6.2. `board_config.h`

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

## 6.3. `wfs1_package_reader.*`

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
- Trả `PackageView` chứa con trỏ/chiều dài không sở hữu cho manifest, layout, asset data.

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

```text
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
```

Chỉ các phần web exporter/validation, golden fixtures và C++ envelope reader đã có. Các bước firmware từ BLE trở đi chưa được tích hợp.

## 7.2. CAPABILITIES JSON

Schema: `shared/schemas/wfs-v1-capabilities.schema.json`.

Runtime validator: `web/device-compatibility.js`, hàm `validateCapabilities()`.

15 field bắt buộc:
`v, upload, pid, cw, ch, cs, bw, bh, obj, assets, json, img, stage, el, wc`.

Các điểm cần nhớ:
- `v=1` là version của CAPABILITIES JSON, không phải WF frame major.
- Profile hiện tại là 240×240 circle.
- Unknown keys bị từ chối.
- Zero là giá trị có ý nghĩa, không được thay bằng default rộng rãi.
- `img=true` yêu cầu element `i`, bitmap width/height dương và ít nhất một asset.
- `img=false` yêu cầu không có `i`, bitmap dimensions bằng 0, asset count bằng 0.
- `wc=1` yêu cầu element `w`.
- `upload=true` yêu cầu stage >=65 bytes và json >0.
- `upload=false` yêu cầu stage=0.

Frontend đã validate CAPABILITIES ngay khi nhận WF response 0x04 và fail-closed nếu response sai. Firmware hiện chưa có code tạo response này.

## 7.3. WF BLE frame — source audit

Frontend UUIDs:
- Service: `f2c6b100-2f3a-4c1b-9d70-8e4a5c6b7100`
- Control RX: `f2c6b101-2f3a-4c1b-9d70-8e4a5c6b7100`
- Control TX: `f2c6b102-2f3a-4c1b-9d70-8e4a5c6b7100`
- Data RX: `f2c6b103-2f3a-4c1b-9d70-8e4a5c6b7100`
- Data TX: `f2c6b104-2f3a-4c1b-9d70-8e4a5c6b7100`

WF frame:
- Magic bytes: `WF`.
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

**Rủi ro frontend cần giữ trong đầu:** `waitForWfsMessage()` hiện lưu một waiter theo response message type. Upload đang tuần tự, nhưng hai request đồng thời chờ cùng response type có thể ghi đè waiter. Không tạo concurrent requests cùng response type nếu chưa thiết kế correlation ID/sequence matching rõ ràng.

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

Manifest do `web/app.js` trong `buildWfsPackage()` tạo, có các field:
- `packageFormatVersion`
- `designId`
- `name`
- `schemaVersion`
- `deviceProfileId`
- `requiredCapabilities`
- `layoutSha256`
- `assets`

Mỗi asset record:
- `assetId`
- `mediaType` — hiện là `image/rgb565`
- `encoding` — hiện là `rgb565le`
- `width`, `height`
- `byteLength`
- `offset` — tính từ đầu asset-data region, không phải đầu package.
- `sha256` — digest của đúng byte range asset.

Ảnh trùng có thể được deduplicate: nhiều object trong layout có thể tham chiếu cùng asset ID. Điều đó hợp lệ; asset record bị trùng ID trong manifest thì không hợp lệ.

C++ envelope reader và Gate B manifest validator hiện đã kiểm tra cấu trúc manifest, asset metadata, giới hạn kích thước, offset liên tục, asset count và SHA-256. Layout object semantics, object-to-asset reference resolution và capability-to-layout consistency vẫn là phần việc kế tiếp.

## 7.8. Golden packages

Các file được tạo qua harness gọi exporter thật, không phải một packer độc lập tự viết để giả lập.

| Fixture | Tổng bytes | Manifest | Layout | Asset bytes | Asset count |
|---|---:|---:|---:|---:|---:|
| `wfs-v1-golden.wfs` | 943 | 277 | 602 | 0 | 0 |
| `wfs-v1-golden-image.wfs` | 1,070 | 478 | 520 | 8 | 1 |
| `wfs-v1-golden-multi-image.wfs` | 1,778 | 705 | 993 | 16 | 2 |

Multi-image fixture có asset thứ hai offset 8, hữu ích cho kiểm tra offset không bằng 0.

---

# 8. Vấn đề đã gặp, rủi ro hiện tại và cách xử lý

Phần này giúp AI mới không lặp lại các cuộc điều tra hoặc tự giải quyết sai vấn đề.

| Vấn đề / rủi ro | Hiện trạng và mức độ | Hướng xử lý / quyết định |
|---|---|---|
| GPIO2/DC và GPIO9/BOOT liên quan strapping | Chưa đo trên board; rủi ro phần cứng thật. | Giữ pin map provisional; kiểm tra reset levels, boot mode, download mode và nhiều lần boot trước khi chốt. |
| Flash size và partition chưa biết | Chưa có JEDEC ID/dung lượng Flash. | Trước lần flash đầu, chạy `esptool --chip esp32c3 -p PORT flash-id`; sau đó mới thiết kế partition. |
| SPI 40 MHz có thể không ổn định | Chỉ là giá trị cũ trong PlatformIO; chưa benchmark với driver mới. | Đo 10/20/40 MHz trên cùng board/dây/màn hình; chọn theo độ ổn định và hiệu năng, không chọn theo cảm tính. |
| Chưa chọn GC9A01 driver | esp_lcd GC9A01 2.0.4 compile/link ở nhánh riêng; chưa chạy hardware. | Giữ experiment riêng; benchmark API, callback, DMA buffer lifetime và màn hình thật trước khi merge. |
| DMA buffer ownership | Chưa có display runtime. | Quy tắc FREE → COMPOSING → IN_FLIGHT → FREE; chỉ giải phóng/reuse sau completion đã xác nhận. Timeout không chứng minh DMA đã dừng. |
| Manifest JSON / asset semantics | Gate A JSON syntax validator và Gate B manifest validator đã có; Gate C host boundary + sanitizer tests PASS. | Tiếp tục layout validator, sau đó mới tích hợp verify vào BLE/storage. Target resource measurements vẫn BLOCKED. |
| Custom parser có thể có bug | Đã chọn prototype no-allocation forward-only parser nhưng chưa code. | Test kỹ UTF-8, `\\uXXXX`, surrogate pairs, escapes, number grammar, duplicate keys, nesting, truncation, trailing bytes. Nếu complexity/risk vượt mức chấp nhận, benchmark ArduinoJson có cap làm fallback. |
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
| Arduino-ESP32 3.1.2 | ESP-IDF managed component; hiện smoke test gọi `initArduino()` | Đã pin, CI build pass; chưa có nhiều Arduino API trong app. |
| ESP-IDF heap APIs | Đo heap trong `app_main.cpp` | Đang dùng. |
| FreeRTOS APIs đi cùng ESP-IDF | Suspend task và task/stack primitives | Đang dùng ở smoke test. |
| C++17 host compiler | Build package reader test trên máy CI | Đang dùng cho host test. |
| OpenSSL libcrypto (host CI) | SHA-256 callback cho host tests | Chỉ là dependency test host; không đồng nghĩa firmware link OpenSSL. |
| Node.js built-in test/runtime APIs | Chạy frontend regression tests | Đang dùng ở CI; không phải runtime trên ESP32. |

Root lockfile khóa dependency graph ESP-IDF/Arduino. Không hiểu nhầm mọi component xuất hiện trong lock đều được link vào binary.

## 9.2. Đang thử nghiệm riêng, chưa được chọn cho main

| Công nghệ | Mục đích | Trạng thái |
|---|---|---|
| `espressif/esp_lcd_gc9a01: 2.0.4` | GC9A01 panel driver trên ESP-IDF esp_lcd | Experiment branch compile/link pass; hardware blocked; chưa merge. |
| ESP-IDF `esp_lcd` / SPI panel IO | Quản lý SPI panel và color transfer | API/source đã kiểm tra trong experiment; runtime chưa kiểm chứng. |

Nhánh experiment: `experiment/gc9a01-panel-init`.

## 9.3. Candidate / chưa tích hợp

| Công nghệ | Vai trò có thể dùng | Lưu ý |
|---|---|---|
| NimBLE (ESP-IDF NimBLE host) | BLE GATT cho WFS transfer | Chưa pin/chọn trong main. Cần xác định một BLE host duy nhất, đo RAM và xác minh integration. |
| NVS (ESP-IDF) | Settings nhỏ, active-slot metadata, boot state | Backend adapter hai key đã có source + host/ESP-IDF build pass; NVS init, handle lifecycle và runtime persistence chưa tích hợp. |
| LittleFS hoặc filesystem phù hợp ESP-IDF | Lưu face slots/staging | Chưa chọn/chốt partition; cần đánh giá wear, mount/recovery và dung lượng. |
| ArduinoJson 7 | JSON parsing fallback | Không tự động dùng. `JsonDocument` cấp phát động; nếu cân nhắc phải có giới hạn và đo peak heap. |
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

- `lv_font_conv`: công cụ build-time có thể chuyển font thành bitmap asset kèm glyph metrics để Web và ESP32 dùng cùng dữ liệu. Nó không tự cung cấp text renderer.
- Elk / MicroQuickJS hoặc engine JS nhỏ tương tự: chỉ là candidate nghiên cứu cho ý tưởng shared JavaScript watch-face; chưa chọn engine.
- Những công cụ trên không được thêm vào Phase 0 khi chưa có quyết định và prototype riêng.

---

# 10. Kiến trúc mục tiêu và cấu trúc firmware hướng tới

Đây là hướng tổ chức dự kiến để các AI hiểu trách nhiệm của từng khối. **Tên module/file dưới đây là đề xuất định hướng, không phải file đã tồn tại và không phải yêu cầu tạo tất cả ngay lập tức.** Chỉ tạo module khi có code thực tế cần đặt vào đó.

## 10.1. Sơ đồ subsystem

```text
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
```

## 10.2. Module responsibility — planned

| Nhóm | Trách nhiệm | File có thể xuất hiện sau này |
|---|---|---|
| Board | Pin, panel geometry, button, bus config | Giữ `main/include/board_config.h`; có thể thêm board-specific source nếu cần. |
| Boot | Khởi tạo hệ thống theo thứ tự, xử lý fallback và startup state | `main/boot/boot_coordinator.*` |
| Display driver | Khởi tạo GC9A01, gửi vùng pixel, quản lý SPI/DMA ownership | `main/display/gc9a01_display.*`, `display_transport.*` |
| Canvas/renderer | Clip, tile, scanline, compositing và scene order | `main/render/display_canvas.*`, `tft_display_canvas.*`, `watch_face_renderer.*` |
| WFS parser | Parse envelope, manifest, layout contract, asset metadata | Đã có `wfs1_package_reader.*` và `wfs1_manifest_validator.*`; chỉ thêm module layout validator khi scope yêu cầu |
| BLE | GATT service, WF framing, session, sequence, ACK/retry | `main/ble/wfs_ble_service.*`, `wfs_transfer_protocol.*` |
| Transfer | State machine nhận chunk, ghi staging, retry/error handling | `main/transfer/transfer_manager.*` |
| Storage | Filesystem, staging, A/B slot, integrity và rollback | `main/storage/face_storage.*`, `face_slot_manager.*` |
| Face management | Active face, fallback face, apply/rollback | `main/face/face_manager.*` |
| Time | Clock source, timezone, NTP và checkpoint | `main/services/time_service.*` |
| Weather | Lấy và cache dữ liệu thời tiết | `main/services/weather_service.*` |
| Power | Sleep, idle policy, radio shutdown, wake sources | `main/power/power_manager.*` |
| Shared contracts | Protocol constants/schema mapping nếu thực sự dùng chung | Giữ schema trong `shared/`; tránh copy logic không cần thiết. |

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

Tài liệu: `docs/phase0/WFS_JSON_PARSER_DECISION.md`.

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
- `\\uXXXX` và surrogate pair.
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
- `byteLength == width * height * 2` với overflow-safe arithmetic.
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

Thư mục: `long_term_vision/`.

Đây là nơi lưu ý tưởng có giá trị lâu dài, không phải backlog đang triển khai.

## 12.1. RENDER-001 — Shared JavaScript watch-face source

File: `long_term_vision/rendering/RENDER-001-shared-javascript-watch-face.md`

Ý tưởng:
- Một nguồn logic JavaScript cho watch face có thể chạy trong browser và ESP32 thông qua runtime/adapter khác nhau.
- Mục tiêu là giảm việc phải viết hai phiên bản logic mặt đồng hồ.
- Candidate từng được nhắc: Elk, MicroQuickJS; chưa chọn engine.
- Cần nghiên cứu RAM/Flash, execution time, sandbox, API surface, deterministic behavior và cách tương tác với WFS binary assets.

Trạng thái: IDEA; HIGH importance, LOW current priority.

Không được thêm engine vào firmware hoặc thay đổi WFS v1 chỉ vì tài liệu này tồn tại.

## 12.2. FONT-001 — Shared bitmap font assets

File: `long_term_vision/rendering/FONT-001-shared-bitmap-font-assets.md`

Ý tưởng:
- Nghiên cứu `lv_font_conv` để tạo bitmap font asset có glyph metrics dùng chung giữa Web và ESP32.
- Có thể giảm sai khác font giữa browser preview và màn hình thật.
- `lv_font_conv` là converter/build-time tool, không phải renderer.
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
5. Pin map nằm tập trung ở `board_config.h`; chưa được coi là đã xác nhận điện học.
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
| WFS1 envelope + JSON + manifest + layout validators | Host strict/sanitizer suites qua các Gate A–D | Host evidence; chưa có target resource measurements. |
| Package Verify + streaming source | Host strict/ASan/UBSan run 46244319225; ESP-IDF build 46244241620 | Compile/test trên host; SHA known-answer chưa chạy trên board. |
| POSIX/VFS package source | Host strict/ASan/UBSan run 46244718192; ESP-IDF build 46244619863 | Chưa chứng minh LittleFS mount/read trên ESP32-C3. |
| LittleFS dependency | ESP-IDF build 46245033985 | Dependency compile/link; chưa mount hoặc có partition. |
| POSIX staging writer | Host strict/ASan/UBSan run 46246004946; ESP-IDF build 46245814209 | Các run này có trước thay đổi từ chối O_APPEND. |
| POSIX writer O_APPEND hardening | Source + regression test commits b1ad207, 0a6ba37, 0be729e | CI của snapshot mới phải được kiểm tra riêng; không dùng run cũ làm bằng chứng. |
| Board/display experiment | Runs 46168117108, 46168744280 | Isolated build only; chưa chạy panel trên phần cứng. |

Trạng thái tổng quát theo source hiện tại:
- WFS1 envelope, bounded JSON, manifest/assets, layout semantics và Package Verify: IMPLEMENTED.
- Target-facing streaming verifier và mbedTLS SHA-256 adapter: IMPLEMENTED; target runtime/resource measurements BLOCKED.
- POSIX/VFS source và staging writer: IMPLEMENTED; writer có thêm hardening O_APPEND, CI mới cần xác nhận.
- LittleFS 1.23.3: direct dependency + compile/link evidence; mount/partition/runtime NOT IMPLEMENTED.
- Storage lifecycle, A/B slot manager, active-slot metadata, cleanup và rollback: NOT IMPLEMENTED; thiết kế baseline nằm trong docs/phase0/STORAGE_DESIGN.md.
- BLE Transfer, renderer/display runtime, time/weather và power management: NOT IMPLEMENTED hoặc chưa tích hợp hoàn chỉnh.
- Physical board tests: BLOCKED; không có tuyên bố phần cứng đã chạy.

---

# 15. Handoff prompt cho AI tiếp nhận

Có thể copy nguyên phần dưới đây khi gửi hồ sơ cho AI khác:

> Bạn đang tham gia dự án ESP32-C3 Smart Watch + Watch Face Studio. Hãy đọc toàn bộ `docs/PROJECT_HANDOFF_REPORT.md`, sau đó kiểm tra source code và các tài liệu kỹ thuật được liên kết trong branch hiện tại.
>
> Đây là repository firmware mới được xây dựng từ đầu. Repository cũ `esp32_very_simple_smart_watch` chỉ là tài liệu tham khảo pin map; không sao chép firmware, PlatformIO setup hoặc thư viện cũ sang đây.
>
> Build system chính thức là ESP-IDF CMake. Baseline hiện tại là ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 managed component. Đừng tự ý chuyển sang PlatformIO hoặc nâng framework nếu chưa có lý do và experiment.
>
> Dự án đang ở Phase 0, chưa phải đồng hồ hoàn chỉnh. Firmware hiện có nền ESP-IDF + Arduino component, board_config, WFS1 envelope/JSON/manifest/layout validators, Package Verify streaming, mbedTLS SHA-256 adapter, POSIX/VFS package source và POSIX staging writer. LittleFS mới được ghim dependency và build/link; chưa mount hoặc tạo partition. Storage lifecycle, A/B slot manager, active-slot metadata, BLE transfer, apply/rollback, renderer/display runtime, time/weather và power management chưa được tích hợp hoàn chỉnh.
>
> Nhiệm vụ kế tiếp được ưu tiên là hoàn thiện storage lifecycle theo `docs/phase0/STORAGE_DESIGN.md`: kiểm tra CI cho writer hardening mới, thiết kế và kiểm thử staging trên host, metadata record/recovery, inactive-slot publication và fault injection. Không thêm mount/partition runtime cho tới khi flash size được đọc từ board; không giả định rename/NVS commit atomic nếu chưa có bằng chứng. Sau khi storage lifecycle vượt host/CI gates mới tích hợp BLE Stop-and-Wait.
>
> Không nhầm compile/link pass với hardware pass. Không khẳng định GPIO2/GPIO9 an toàn, SPI 40 MHz ổn định, driver đã chạy, Flash size đã biết hoặc partition đã chốt. Chủ dự án hiện chưa có board để test; tiếp tục host-side tests và CI cho các việc không phụ thuộc hardware. Trước lần flash đầu tiên, nhắc chủ dự án chạy `esptool --chip esp32c3 -p PORT flash-id`.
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

---

# 14. Bản đồ quyết định kỹ thuật — lựa chọn nào kéo theo điều gì?

Phần này giúp AI tiếp nhận không chỉ biết “đang dùng thư viện X”, mà còn hiểu vì sao chọn X, nếu đổi sang Y thì hệ quả nào sẽ xuất hiện, và điều kiện nào buộc ta phải đổi quyết định.

## 14.1. Quy tắc đọc trạng thái lựa chọn

- **ĐANG DÙNG:** có trong source/build hiện tại.
- **ĐÃ PIN:** version đã được khóa trong cấu hình hoặc lockfile.
- **ỨNG VIÊN ƯU TIÊN:** hướng đang muốn thử trước, chưa phải quyết định cuối cùng.
- **THỬ NGHIỆM RIÊNG:** đã có nhánh/probe độc lập; chưa tích hợp vào firmware chính.
- **CHƯA CHỌN:** cần benchmark, kiểm tra tương thích hoặc kiểm tra phần cứng.
- **KHÔNG DÙNG MẶC ĐỊNH:** có thể dùng trong trường hợp đặc biệt, nhưng không được tự ý đưa vào kiến trúc nền.

Không biến một ứng viên thành thư viện “đang sử dụng” chỉ vì tên của nó xuất hiện trong tài liệu hoặc lockfile. Lockfile có thể chứa dependency gián tiếp; sự hiện diện trong lockfile không chứng minh component đã được link hoặc chạy.

## 14.2. RAM và cách cấp phát bộ nhớ

### Mục tiêu

ESP32-C3 không có PSRAM trong cấu hình phần cứng mục tiêu. Vì vậy phải kiểm soát cả tổng heap còn trống, kích thước vùng nhớ liên tục lớn nhất, heap DMA-capable, stack từng task, bộ nhớ đỉnh trong lúc nhận/kiểm tra/áp dụng package và phân mảnh heap sau nhiều chu kỳ hoạt động.

Không chỉ nhìn con số free heap. Một thao tác có thể thất bại dù tổng heap còn nhiều nếu không có block liên tục đủ lớn hoặc block phù hợp capability.

### So sánh các cách quản lý bộ nhớ

| Phương án | Ưu điểm | Nhược điểm / lỗi có thể gặp | Hệ quả trong dự án | Định hướng |
|---|---|---|---|---|
| Buffer tĩnh có kích thước cố định | Dung lượng biết trước; không phân mảnh trong vòng đời; dễ kiểm tra giới hạn | Chiếm RAM suốt vòng đời; cấu hình quá lớn làm giảm RAM cho task/stack; nhiều buffer cộng dồn có thể vượt ngân sách | Hợp với scanline/tile, parser scratch và queue nhỏ nếu tính kích thước trước | **Ưu tiên cho buffer quan trọng, giới hạn rõ** |
| Buffer do caller cấp phát | Module không giấu chi phí RAM; bên gọi quyết định kích thước/vòng đời; dễ test thiếu chỗ | Caller phải giữ buffer đủ lâu; có thể truyền sai kích thước hoặc tái sử dụng khi tác vụ chưa xong | Hợp với manifest parser, package validator và DMA buffer | **Ưu tiên cho parser và dữ liệu DMA** |
| ESP-IDF heap_caps_malloc / heap_caps_* | Chọn vùng nhớ theo capability như DMA hoặc 8-bit; kiểm tra heap theo từng vùng | Vẫn là cấp phát động; có thể thất bại/phân mảnh; phải giải phóng đúng; sai capability khiến driver không dùng được buffer | Chỉ dùng khi kích thước/vòng đời cần linh hoạt; kiểm tra nullptr và log heap; không cấp phát trong ISR callback | **Dùng có kiểm soát cho tài nguyên runtime cần capability** |
| malloc/free hoặc new/delete | API quen thuộc; tương thích nhiều thư viện C/C++ | Không thể hiện rõ yêu cầu DMA; cấp phát lặp có thể phân mảnh; ownership dễ mơ hồ | Không cấm tuyệt đối, nhưng không dùng làm mặc định cho buffer lớn, DMA hoặc đường chạy thời gian thực | **Hạn chế; chỉ dùng khi lifetime và failure path rõ** |
| std::vector, std::string và container động | Dễ viết, dễ bảo trì | Có thể tăng capacity, copy hoặc reallocate; khó dự đoán đỉnh RAM nếu dữ liệu đến từ package | Có thể dùng trong host tests/tooling; firmware chỉ dùng khi giới hạn input và đo peak rõ | **Không dùng vô tư trong firmware path xử lý package** |
| FreeRTOS queue/task stack | Đồng bộ giữa task; queue giới hạn được số phần tử | Queue copy payload lớn sẽ tốn RAM; stack quá lớn lãng phí, quá nhỏ gây overflow | Queue chỉ chứa event/descriptor nhỏ; dữ liệu lớn giữ trong buffer riêng; đo stack high-water | **Ưu tiên event queue nhỏ, không đẩy nguyên asset vào queue** |

**Lưu ý:** heap_caps_* là API quản lý/chọn heap của ESP-IDF, không phải allocator riêng thay thế mọi allocator. Buffer tĩnh cũng không tự động tốt nếu khai báo quá nhiều hoặc lifetime quá dài.

### Quy tắc RAM dự kiến cho firmware

1. Không tạo framebuffer RGB565 toàn màn hình làm mặc định: 240 × 240 × 2 = **115.200 byte** (xấp xỉ 112,5 KiB), chưa tính buffer phụ.
2. Thử scanline/tile theo DISPLAY_BENCHMARK.md: 240×1 = 480 B; 240×8 = 3.840 B; 240×16 = 7.680 B; 32×32 = 2.048 B; 64×64 = 8.192 B.
3. Không giữ nhiều bản sao của manifest, layout JSON hoặc asset nếu chỉ cần view vào buffer nguồn.
4. Parser dùng scratch do caller cấp, giới hạn độ sâu và số asset; không tạo JSON DOM mặc định.
5. BLE callback không parse JSON, ghi filesystem, hash toàn package, render hoặc cấp phát bộ nhớ lớn.
6. Queue chỉ chuyển event/descriptor; task xử lý mới làm công việc nặng.
7. Mọi cấp phát runtime phải có đường xử lý thất bại.
8. Đo heap tại các checkpoint M0–M9 khi bộ tài liệu memory budget được đối chiếu/phục hồi; hiện không được coi số đo phần cứng là đã có.

### Trạng thái hiện tại

- app_main.cpp mới ghi snapshot M0/M1 bằng heap_caps_get_*; đây là smoke test, chưa phải memory manager toàn hệ thống.
- Chưa có memory pool, allocator wrapper hay budget runtime hoàn chỉnh.
- Chưa có số đo heap khi BLE, Wi-Fi/TLS, LittleFS, display DMA và parser hoạt động cùng nhau.
- Không được kết luận hệ thống “đủ RAM” chỉ từ CI build.

## 14.3. JSON manifest: parser tự viết hay ArduinoJson?

| Lựa chọn | Ưu điểm | Nhược điểm / trường hợp có thể lỗi | Nếu chọn trong dự án |
|---|---|---|---|
| ArduinoJson 7 với JsonDocument | Phổ biến; API rõ; xử lý JSON chuẩn; giảm rủi ro tự viết parser sai cú pháp | DOM cần RAM theo cấu trúc/nội dung; allocation có thể tăng theo manifest; phải giới hạn input, nesting và đo peak; không tự giải quyết semantic validation WFS | Dễ phát triển hơn nhưng có nguy cơ tạo đỉnh RAM khó dự đoán nếu parse toàn manifest |
| Parser streaming/forward-only tự viết | Không tạo DOM; chỉ trích xuất trường cần thiết; scratch cố định; phù hợp schema hẹp | Tự chịu trách nhiệm JSON grammar, UTF-8, escape, surrogate pair, duplicate key, number parsing, overflow, nesting và input độc hại | Ít RAM nếu làm đúng, nhưng chi phí kiểm thử/bảo trì cao |
| Parser C nhỏ có sẵn, ví dụ jsmn | Nhẹ, ít phụ thuộc; token hóa thay vì tạo object tree lớn | Cần token array; vẫn phải tự kiểm tra ngữ nghĩa, duplicate key, UTF-8, giới hạn token | Phương án dự phòng cần benchmark, không tự động tốt hơn streaming parser |
| ArduinoJson có filter/giới hạn | Có thể giảm trường cần giữ và tránh lưu dữ liệu không cần thiết | Vẫn phải xác minh memory pool/allocation của đúng version; filter không thay thế kiểm tra input độc hại | Fallback thực dụng nếu parser tự viết không đạt độ tin cậy |

**Định hướng hiện tại:** prototype parser streaming, không cấp phát động, theo WFS_JSON_PARSER_DECISION.md. Đây chỉ là quyết định thử nghiệm, chưa có code và chưa đo trên ESP32-C3.

**Điều kiện phải dừng hoặc đổi hướng:** nếu không xử lý đúng Unicode/escape/duplicate key/number overflow/nesting/truncation; parser quá phức tạp; test adversarial không bao phủ được; hoặc chi phí bảo trì lớn hơn lợi ích RAM. Khi đó benchmark parser có sẵn (ArduinoJson 7 hoặc parser token-based) với cùng golden/adversarial fixtures, đo peak heap và stack rồi mới quyết định.

**Không được:** tự viết parser sơ sài chỉ để tuyên bố zero allocation. Zero allocation không có nghĩa zero bug.

## 14.4. Driver màn hình GC9A01

| Lựa chọn | Ưu điểm | Nhược điểm / hệ quả | Trạng thái |
|---|---|---|---|
| espressif/esp_lcd_gc9a01 + ESP-IDF esp_lcd | Tích hợp tự nhiên với ESP-IDF; có SPI transaction/callback hoàn tất; hỗ trợ truyền màu bất đồng bộ; phù hợp kiểm soát DMA ownership | Phải giữ buffer đến callback; callback trong đường ISR phải rất nhẹ; cấu hình bus/panel khớp version IDF; macro tiện ích có thể đặt clock/queue không phù hợp | **Ứng viên ưu tiên**; probe compile/link pass trên nhánh thử nghiệm, chưa chạy board |
| TFT_eSPI | API Arduino quen thuộc; nhiều ví dụ; hỗ trợ nhiều màn hình và tiện ích đồ họa | Có thể tự quản lý SPI/buffer; nếu trộn với esp_lcd dễ có hai nơi sở hữu bus hoặc DMA; phải hiểu rõ buffer/transaction; cấu hình cũ không mặc nhiên phù hợp | Không mang sang chỉ vì repo cũ dùng; chưa chọn |
| Tự viết driver SPI/GC9A01 | Kiểm soát giao thức và buffer | Tự xử lý init sequence, window addressing, pixel transfer, lỗi bus và đồng bộ; tăng rủi ro bug phần cứng | Không ưu tiên trừ khi driver có sẵn không đáp ứng yêu cầu đã đo |

### Hệ quả nếu chọn esp_lcd

- Chỉ một nơi sở hữu SPI bus và panel IO.
- Không để Arduino/TFT_eSPI và ESP-IDF cùng begin hoặc cấu hình lại bus.
- Buffer IN_FLIGHT không được sửa/giải phóng đến khi completion callback xác nhận xong.
- Callback chỉ dùng thao tác ISR-safe; không log, cấp phát, render, ghi file hoặc chờ khóa.
- Queue depth 1 là điểm xuất phát của probe, không phải con số tối ưu đã benchmark.
- Tránh macro GC9A01 tiện ích nếu macro tự áp 80 MHz; truyền clock từ board config.
- Trong IDF 5.3.2, component probe dùng trường rgb_endian; không bê tên field từ phiên bản khác.

**Định hướng:** tiếp tục esp_lcd_gc9a01 2.0.4 trong nhánh thử nghiệm; chỉ tích hợp vào main sau kiểm tra init, màu, callback, DMA ownership và benchmark thực tế. Chưa chốt SPI 40 MHz.

### SPI clock

| Tần số | Điều có thể đạt | Rủi ro cần kiểm tra |
|---|---|---|
| 10 MHz | Tín hiệu thường dễ ổn định hơn với dây nối thử nghiệm | Tốc độ cập nhật thấp hơn |
| 20 MHz | Điểm cân bằng tiềm năng | Vẫn cần kiểm tra dây, nguồn và module |
| 40 MHz | Tốc độ truyền cao hơn | Dễ gặp lỗi tín hiệu với dây jumper dài, module hoặc layout không tốt |

Ba mức 10/20/40 MHz phải benchmark trên cùng phần cứng, pattern và driver. Chỉ chọn theo độ ổn định và độ trễ đo được; không lấy 40 MHz từ platformio.ini cũ làm kết luận.

## 14.5. BLE host / Bluetooth stack

| Lựa chọn | Ưu điểm | Nhược điểm / rủi ro | Định hướng |
|---|---|---|---|
| NimBLE | Thường có footprint RAM nhỏ hơn Bluedroid; phù hợp BLE-only và ESP32-C3 hạn chế RAM | API/integration phải khớp ESP-IDF/Arduino component; cần xác minh GATT, MTU, callback và browser/phone | **Ứng viên ưu tiên**, chưa tích hợp/đo trong firmware hiện tại |
| Bluedroid | Stack trưởng thành, hỗ trợ nhiều profile và hệ sinh thái ESP32 rộng | Footprint thường lớn hơn; có thể tốn RAM không cần cho BLE GATT đơn giản | Chỉ chọn nếu NimBLE thiếu tính năng hoặc lỗi tương thích được chứng minh |
| Arduino BLE wrapper | API dễ tiếp cận với Arduino ecosystem | Có thể kéo theo stack/host và cách khởi tạo riêng; dễ nhầm lẫn với host IDF nếu khởi tạo hai lần | Không dùng song song với BLE host khác; phải xác định wrapper bọc stack nào |

**Quy tắc kiến trúc:** chỉ có một BLE host trong firmware. Không để Arduino wrapper và ESP-IDF tự khởi tạo hai host độc lập.

**Định hướng tạm thời:** NimBLE là ứng viên ưu tiên vì RAM, nhưng phải có prototype tối thiểu chứng minh init một lần, advertise/connect/GATT/MTU/disconnect và shutdown sạch. Chưa ghi NimBLE là thư viện đang dùng.

BLE callback chỉ nhận dữ liệu tối thiểu, kiểm tra khung cơ bản và chuyển event/descriptor sang task xử lý. Ghi LittleFS, SHA-256, parse manifest và apply face phải chạy ngoài callback.

## 14.6. Wi-Fi, TLS và chính sách radio

Wi-Fi/TLS và BLE cùng tồn tại có thể tạo đỉnh RAM cao, đặc biệt khi TLS handshake/certificate buffer hoạt động. Hiện chưa có số đo firmware mới để kết luận bắt buộc phải tắt radio nào.

**Chính sách an toàn đề xuất cho prototype đầu tiên:**
1. Không bật Wi-Fi và BLE cùng lúc trong lần tích hợp ban đầu.
2. Nếu đồng bộ thời tiết qua Wi-Fi: kết nối → tải dữ liệu → đóng socket/HTTP/TLS → tắt Wi-Fi → xác nhận giải phóng tài nguyên → mới cho phép BLE.
3. Nếu transfer BLE: giữ Wi-Fi tắt trong phiên transfer.
4. Đo heap trước/sau mỗi giai đoạn và xác nhận heap phục hồi sau disconnect.
5. Chỉ xem xét coexistence sau benchmark heap/stack và kiểm tra radio thực tế.

Đây là chính sách tuần tự hóa để giảm rủi ro, chưa phải kết quả đo chứng minh hai radio không thể hoạt động cùng lúc.

## 14.7. Filesystem, NVS và partition

| Lựa chọn | Dùng cho | Ưu điểm | Nhược điểm / rủi ro |
|---|---|---|---|
| NVS | Cấu hình nhỏ, active slot ID, metadata cần cập nhật nguyên tử | Phù hợp key-value; có cơ chế lưu trữ riêng ESP-IDF | Không phù hợp lưu ảnh/package lớn; cần version và phục hồi metadata |
| LittleFS | Face slot A/B, staging package và asset file | Hợp với file; có wear-leveling | Cần partition đủ lớn; ghi/flush/rename và power-loss phải thử trên phần cứng |
| SPIFFS | Lựa chọn lịch sử ở dự án cũ | Có mặt trong nhiều dự án Arduino cũ | Không mặc định mang sang; giới hạn/hành vi khác LittleFS; tránh duy trì hai filesystem nếu không cần |

**Định hướng:** NVS cho metadata nhỏ; LittleFS cho file package/face. Đây là kiến trúc mục tiêu, chưa có filesystem runtime hoặc A/B slot implementation trong main.

### Partition

- Chưa chốt partition table.
- Chưa xác nhận dung lượng Flash thực.
- CI đang dùng cấu hình flash mặc định 2 MB; đó không phải kết quả đọc JEDEC ID.
- Chưa quyết định OTA có trong phạm vi sản phẩm hay không.
- Không tính dung lượng LittleFS/A-B/staging bằng cách đoán.

Trước khi chốt flash-size/partition hoặc flash firmware, phải nhắc người dùng chạy esptool --chip esp32c3 -p PORT flash-id khi họ có board. Sau đó mới thiết kế partition theo dung lượng thực, bootloader/app size và nhu cầu OTA nếu có.

## 14.8. Hash và kiểm tra tính toàn vẹn

- WFS1 envelope reader nhận Sha256Function callback; không tự phụ thuộc SHA provider cụ thể.
- Host test dùng OpenSSL EVP để tính SHA-256.
- Firmware chưa nối callback với provider SHA-256 của ESP-IDF/mbedTLS.
- Hướng ưu tiên là dùng provider có sẵn trong ESP-IDF thay vì tự viết SHA-256. Phải kiểm tra API/version IDF 5.3.2, build config và chi phí RAM/stack trước khi chốt.
- CRC32 IEEE trong envelope reader là code nội bộ.
- Không nhầm CRC32 header với SHA-256 payload/layout/asset: chúng kiểm tra các phạm vi dữ liệu khác nhau.

## 14.9. Frontend và thư viện JavaScript

| Lựa chọn | Ưu điểm | Nhược điểm / hệ quả | Trạng thái |
|---|---|---|---|
| Vanilla JavaScript hiện tại | Không cần bundler/framework; dễ chạy offline; ít dependency | Khi app lớn, global namespace và file lớn khó bảo trì; cần ranh giới module rõ | **Đang dùng** |
| React/Vue/Svelte hoặc bundler | Component hóa, hệ sinh thái và tooling tốt | Thêm dependency/build pipeline; tăng độ phức tạp offline/đóng gói; chưa có nhu cầu bắt buộc | Không chuyển framework trong Phase 0 |
| Shared JS runtime trên firmware | Có tiềm năng dùng chung logic web/ESP32 | Tốn ROM/RAM; cần sandbox/API ổn định, GC/runtime và kiểm soát thời gian; chưa chứng minh khả thi trên C3 | RENDER-001 dài hạn, không triển khai Phase 0 |
| lv_font_conv | Có thể tạo bitmap font cùng metrics để hai phía dùng chung dữ liệu glyph | Converter không phải renderer; vẫn cần định dạng asset, reader, layout và fallback; tốn flash | FONT-001, chưa tích hợp |

Frontend hiện không có React/Vue/Vite hay package manager build step. JavaScript được nạp trực tiếp bằng script defer trong index.html. Một số script expose API qua window/globalThis; thứ tự script là dependency quan trọng.

## 14.10. Quy tắc ghi nhận quyết định mới

Mỗi lựa chọn thư viện/kiến trúc ảnh hưởng RAM, độ ổn định, kích thước firmware hoặc khả năng bảo trì phải ghi:

1. Vấn đề thực tế cần giải quyết.
2. Các lựa chọn được cân nhắc (A/B/C), đúng version và nguồn.
3. Ưu điểm của từng lựa chọn.
4. Nhược điểm, lỗi có thể xảy ra và chi phí chuyển đổi.
5. Tác động lên RAM/Flash/CPU/latency/stack/độ phức tạp.
6. File nào sẽ thêm/sửa/xóa và module nào bị ảnh hưởng.
7. Lựa chọn đề xuất và lý do.
8. Bằng chứng cần có: source audit, host test, CI build, hardware test/benchmark.
9. Điều kiện chấp nhận, rollback và khi nào phải xem xét lại.
10. Trạng thái PROPOSED / PROTOTYPED / ACCEPTED / REJECTED / DEFERRED.

Không chọn thư viện chỉ vì phổ biến hoặc API dễ dùng. Phải chọn theo ràng buộc ESP32-C3, khả năng đo, mức độ kiểm soát bộ nhớ và chi phí bảo trì.

---

# 15. Bản đồ file: vai trò, thư viện và liên kết giữa các file

Bảng dưới mô tả liên kết trực tiếp đã xác định từ source/config hiện tại. “Chưa có liên kết runtime” nghĩa là file có mặt trong repo nhưng chưa được main firmware gọi hoặc nạp vào ứng dụng. Không suy luận quan hệ chỉ vì hai file cùng thư mục.

## 15.1. Firmware source hiện có

| File | Vai trò hiện tại | Thư viện/API trực tiếp | Liên kết trực tiếp |
|---|---|---|---|
| main/app_main.cpp | Smoke test khởi động; đo heap M0/M1; gọi Arduino init; dừng task sau kiểm tra | Arduino-ESP32 Arduino.h; ESP-IDF heap capabilities, chip info, logging; FreeRTOS task | main/include/board_config.h; đăng ký bởi main/CMakeLists.txt; component phụ thuộc arduino-esp32 |
| main/include/board_config.h | Single source of truth tạm thời cho pin, kích thước màn hình, RGB565 và SPI clock candidate | C++ standard; không có thư viện ngoài | Được include bởi main/app_main.cpp; display/button modules tương lai phải đọc từ đây |
| main/wfs/wfs1_package_reader.h | Public API, PackageView, PackageError, SHA callback và header constants | C++ standard cstddef/cstdint | Được include bởi .cpp, host test và dự kiến transfer/validator module gọi |
| main/wfs/wfs1_package_reader.cpp | Kiểm tra WFS1 64-byte envelope, CRC32, section length, payload SHA-256 qua callback; trả zero-copy PackageView | C++ standard cstring/limits; không gọi JSON library | wfs1_package_reader.h; compile trong main/CMakeLists.txt; test bởi tests/firmware/wfs1_package_reader_test.cpp |
| main/CMakeLists.txt | Đăng ký source firmware và component requirement | ESP-IDF CMake Component Manager | Compile app_main.cpp, wfs/wfs1_package_reader.cpp, wfs/wfs1_json_validator.cpp and wfs/wfs1_manifest_validator.cpp; include dirs . / include / wfs; REQUIRES arduino-esp32 |
| Root CMakeLists.txt | Entry point build ESP-IDF | ESP-IDF CMake project system | Nạp IDF_PATH/tools/cmake/project.cmake, đặt project name |
| main/idf_component.yml | Khai báo component dependencies | ESP-IDF Component Manager; arduino-esp32 3.1.2, IDF constraint >=5.3 | Được Component Manager dùng khi resolve dependencies; kết quả ghi dependencies.lock |
| dependencies.lock | Khóa kết quả resolve dependency | ESP-IDF Component Manager lock format | Liên quan main/idf_component.yml; không có nghĩa mọi component trong lock được link vào app |
| sdkconfig.defaults | Cấu hình mặc định build-time | ESP-IDF Kconfig | Được ESP-IDF build system đọc; chưa phải cấu hình partition hoàn chỉnh |

## 15.2. Frontend source hiện có

| File | Vai trò hiện tại | Thư viện/API trực tiếp | Liên kết trực tiếp |
|---|---|---|---|
| index.html | Entry point UI/PWA; xác định thứ tự nạp CSS/JS | Browser HTML/CSS/JS; Google Fonts là nguồn font bên ngoài tùy kết nối | Nạp web/styles.css, web/template-studio.css, web/device-compatibility.js, web/device-profile.js, web/watch-face-catalog.js, web/app.js, web/template-studio.js |
| web/app.js | Logic chính: state/design, render, lưu draft, import/export, WFS package/transfer UI | Vanilla JS; DOM, Canvas 2D, localStorage, browser Web APIs; Web Crypto/Bluetooth/File APIs ở các đường chức năng tương ứng | Dùng WfsDeviceCompatibility, WFSDeviceProfile, catalog globals; phát event wfs:ready; script chính trong index.html |
| web/device-compatibility.js | Kiểm tra tương thích object, chunk size và CAPABILITIES response | Vanilla JS; không cần thư viện ngoài; có wrapper CommonJS cho Node tests | Expose WfsDeviceCompatibility; nạp trước app.js; dùng bởi app.js và tests/helpers/wfs-exporter-harness.cjs |
| web/device-profile.js | Chuẩn hóa, validate, migrate và lưu device profile | Vanilla JS; JSON, localStorage | Expose WFSDeviceProfile; nạp trước app.js |
| web/watch-face-catalog.js | Catalog 32 template/preset; render thumbnail/live preview và tạo object model | Vanilla JS; Canvas 2D | Expose WfsWatchFacePresets và catalog globals; nạp trước app.js/template-studio.js |
| web/template-studio.js | Giao diện Template Studio, gallery và preview frame | Vanilla JS; DOM, Canvas 2D, browser timers/visibility API | Đọc WfsTemplateFaces, WfsExtendedTemplateFaces, WfsWatchFacePresets; chờ wfs:ready; dùng web/template-studio.css |
| web/glyph-atlas.js | Hàm đóng gói bitmap glyph thành atlas và metadata | Vanilla JS; không cần thư viện ngoài | Expose WfsGlyphAtlas; **hiện không được index.html nạp**, chưa là runtime dependency |
| web/styles.css | Style chính app và responsive layout | CSS thuần | Được nạp từ index.html |
| web/template-studio.css | Style riêng Template Studio | CSS thuần | Được nạp từ index.html, dùng cùng template-studio.js |

**Lưu ý frontend:** schema JSON trong shared/schemas là contract/data files; không mặc định browser tự load tất cả schema chỉ vì chúng tồn tại. Phải kiểm tra đường validate thực tế trong app.js và test trước khi khẳng định schema nào đang chạy runtime.

## 15.3. Schema và dữ liệu dùng chung

| File | Vai trò | Được liên hệ bởi |
|---|---|---|
| shared/schemas/watch-face.schema.json | Schema thiết kế watch face | Frontend validation/test và quy trình audit |
| shared/schemas/watch-face-project.schema.json | Schema project/document chứa watch face | Frontend data contract và fixtures |
| shared/schemas/device-profile.schema.json | Schema device profile | web/device-profile.js logic tương ứng và test/audit |
| shared/schemas/wfs-v1-capabilities.schema.json | Contract response CAPABILITIES WFS v1 | web/device-compatibility.js, tests/frontend/wfs-capabilities.test.cjs, docs/phase0/WFS_V1_AUDIT.md |
| shared/schemas/examples/minimal-watch-face-v1.json | Ví dụ document watch face tối thiểu | Tham khảo/test schema |
| shared/schemas/examples/minimal-watch-face-project-v1.json | Ví dụ project tối thiểu | Tham khảo/test schema |

Schema là hợp đồng dữ liệu, không phải firmware module. Khi sửa schema phải kiểm tra validator, exporter, fixture và tài liệu tương ứng.

## 15.4. Host tests, frontend tests và fixtures

| File/nhóm file | Vai trò | Dependency và file liên quan |
|---|---|---|
| tests/firmware/wfs1_package_reader_test.cpp | Host test C++ cho WFS1 envelope reader | C++ standard library, OpenSSL EVP; link main/wfs/wfs1_package_reader.h/.cpp; đọc tests/fixtures/*.wfs |
| tests/helpers/wfs-exporter-harness.cjs | Chạy exporter thực tế trong Node VM để tạo golden package | Node built-ins fs/path/vm/crypto; dùng web/device-compatibility.js, web/app.js và design fixtures |
| tests/frontend/*.test.cjs | Regression tests wave background, capabilities, chunk size và golden package | Node built-ins/test harness; kiểm tra web/, shared/schemas/, tests/fixtures/ |
| tests/fixtures/wfs-v1-capabilities.json | CAPABILITIES response mẫu | tests/frontend/wfs-capabilities.test.cjs |
| tests/fixtures/wfs-v1-golden*.wfs | Binary golden packages: no image, one image, multiple images | C++ host package reader tests và frontend exporter regression tests |
| tests/fixtures/wfs-v1-golden*design.json | Input design nguồn tạo golden packages | tests/helpers/wfs-exporter-harness.cjs và tests/tools/ |
| tests/tools/generate-wfs-v1-golden*.cjs | Tạo lại golden fixture bằng exporter/harness | Node.js, exporter harness, design fixtures và frontend source |

## 15.5. CI / cấu hình repository

| File | Vai trò | Liên kết |
|---|---|---|
| .github/workflows/firmware-build.yml | Build firmware bằng ESP-IDF trên CI | Root CMake, main/, sdkconfig.defaults, dependencies.lock |
| .github/workflows/firmware-host-tests.yml | Compile/run C++ host tests strict warnings | main/wfs/wfs1_package_reader.*, tests/firmware/, .wfs fixtures, OpenSSL |
| .github/workflows/frontend-tests.yml | Chạy Node frontend regression tests | web/, shared/schemas/, tests/frontend/, tests/helpers/, fixtures |
| .gitignore | Quy tắc loại file sinh ra khỏi Git | Ảnh hưởng build artifacts/local files; phải giữ dependencies.lock được commit |
| .vscode/extensions.json | Gợi ý extension editor | Không phải runtime dependency |

## 15.6. Tài liệu kỹ thuật hiện có

| File | Nội dung chính | File/source cần đọc kèm |
|---|---|---|
| docs/phase0/PHASE0_STATUS.md | Trạng thái phase/gate và bằng chứng | Tất cả phase docs và CI links |
| docs/phase0/BOARD_CONFIGURATION.md | Pin map, legacy hardware reference, điều kiện xác nhận | main/include/board_config.h, HARDWARE_PREFLIGHT.md |
| docs/phase0/HARDWARE_PREFLIGHT.md | Kiểm tra chip/flash/strapping trước khi flash | Board config, boot checklist |
| docs/phase0/HARDWARE_BOOT_CHECKLIST.md | Checklist boot/reset/strap | board_config.h, hardware schematic |
| docs/phase0/DISPLAY_BENCHMARK.md | Kế hoạch driver, buffer, DMA và đo hiệu năng | board_config.h, display probe trên nhánh experiment |
| docs/phase0/WFS_V1_AUDIT.md | Audit schema/exporter/package/asset contract | web/app.js, device-compatibility.js, shared/schemas/, golden fixtures, package reader |
| docs/phase0/WFS_JSON_PARSER_DECISION.md | Quyết định prototype manifest parser | wfs1_package_reader.*, WFS_V1_AUDIT.md, golden fixtures |
| docs/PROJECT_HANDOFF_REPORT.md | Bản đồ tổng hợp để AI/contributor tiếp nhận | Không thay thế tài liệu kỹ thuật chuyên sâu |

## 15.7. Long-term vision và quan hệ với source hiện tại

| File | Ý tưởng | Trạng thái và ranh giới |
|---|---|---|
| long_term_vision/README.md | Index ý tưởng dài hạn | Backlog ý tưởng, không tự động thành roadmap đang làm |
| long_term_vision/IDEA_TEMPLATE.md | Mẫu ghi nhận ý tưởng | Tài liệu, không có runtime dependency |
| long_term_vision/rendering/RENDER-001-shared-javascript-watch-face.md | Dùng chung logic JavaScript giữa web và firmware | IDEA; không thêm JS engine vào Phase 0 |
| long_term_vision/rendering/FONT-001-shared-bitmap-font-assets.md | Khảo sát lv_font_conv và bitmap font dùng chung | IDEA; converter chưa được thêm vào firmware, LVGL không phải dependency mặc định |

### File/module dự kiến cho các phase sau — chưa tồn tại trong source hiện tại

Tên dưới đây là tên vai trò dự kiến, không phải cam kết phải tạo đúng từng file. Chỉ tạo khi module thực sự bắt đầu và có ranh giới trách nhiệm rõ.

| Module/file dự kiến | Trách nhiệm | Liên kết dự kiến |
|---|---|---|
| main/board/display_panel.* | Khởi tạo GC9A01, panel IO, SPI bus và orientation | board_config.h, ESP-IDF esp_lcd, driver GC9A01 được chọn |
| main/display/display_canvas.* | API vẽ cấp cao, clip, dirty region và backend | Display panel, renderer, tile buffer |
| main/display/tile_renderer.* | Render scanline/tile, composite layer bottom-to-top | Canvas, watch-face model, asset reader |
| main/display/dma_buffer.* | Ownership FREE/COMPOSING/IN_FLIGHT/FREE | esp_lcd completion callback, renderer |
| main/wfs/wfs1_manifest_validator.* | Parse/validate manifest và asset metadata có giới hạn, không DOM; caller cung cấp scratch records | wfs1_package_reader.*, wfs1_json_validator.*, hash provider |
| main/wfs/wfs1_asset_validator.* | Kiểm tra asset ID, offset, length, dimension và SHA | Manifest parser, package view, SHA provider |
| main/wfs/wfs1_capabilities.* | Sinh CAPABILITIES từ khả năng thật firmware | Board config, memory/storage limits, supported elements |
| main/ble/ble_service.* | Một BLE host duy nhất, GATT và event handoff | NimBLE nếu được chọn, transfer manager |
| main/ble/transfer_manager.* | Stop-and-Wait, sequence, ACK, retry, timeout, state machine | BLE service, package writer, event queue |
| main/storage/face_storage.* | Staging, A/B slots, verify-before-activate, rollback | LittleFS, NVS metadata, partition table |
| main/runtime/app_coordinator.* | Điều phối boot, display, BLE, Wi-Fi và sleep | Các coordinator/service đã triển khai |
| main/network/weather_client.* | Lấy thời tiết, đóng tài nguyên network/TLS đúng vòng đời | Wi-Fi, HTTP/TLS, JSON nhỏ có giới hạn |
| main/power/power_manager.* | Idle/light sleep và wakeup | ESP-IDF power management, GPIO wake sources |
| main/watchface/watch_face_model.* | Model đã validate cho renderer | Manifest/asset validator, renderer |
| main/diagnostics/memory_monitor.* | Checkpoint heap, largest block, DMA heap, stack high-water | ESP-IDF heap APIs, FreeRTOS |

Không tạo tất cả file này ngay. Trước tiên hoàn thành WFS1 manifest validator; sau đó mới triển khai storage/transfer/display theo dependency thực tế. Giữ số module vừa đủ, tránh wrapper rỗng.

---

# 16. Quy trình phân tích một lựa chọn thư viện trước khi code

Khi AI đề xuất thay thư viện hoặc thêm dependency, phải trả lời cụ thể:

1. A và B khác nhau ở cách lưu dữ liệu như thế nào?
2. Dữ liệu được copy hay giữ zero-copy? Có DOM/token array không?
3. Bộ nhớ đỉnh có thể tính trước không? Giới hạn nào điều khiển nó?
4. Có cấp phát trong callback/ISR hoặc vòng lặp thường xuyên không?
5. Nếu hết RAM, API trả lỗi, assert, reset hay ném exception?
6. Có thể chạy host test bằng cùng source không?
7. Có tương thích ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 đã pin không?
8. Ảnh hưởng tới Flash, build time, dependency tree và license?
9. Những file nào cần thêm/sửa? File hiện tại nào gọi API mới?
10. Benchmark/test nào đủ để chọn, và tiêu chí rollback là gì?

Kết quả phải có bảng A/B, luồng dữ liệu/bộ nhớ, lựa chọn đề xuất, rủi ro còn lại, danh sách file bị ảnh hưởng và test cần chạy.

Không kết luận kiểu “A nhẹ hơn B” nếu không chỉ rõ version, cấu hình, dữ liệu thử và phép đo. Nếu chưa có số đo thì ghi **ước lượng/giả thuyết**, không ghi như sự thật.

---

# 17. Những điểm cần đồng bộ trong các tài liệu kỹ thuật

1. docs/phase0/DISPLAY_BENCHMARK.md có đoạn lịch sử nói dependencies.lock bị .gitignore; trạng thái mới là lockfile đã commit và CI dùng nó. Khi chỉnh tài liệu display, sửa đoạn lịch sử hoặc ghi rõ snapshot cũ.
2. MEMORY_BUDGET.md từng được nhắc trong trao đổi cũ nhưng không xuất hiện trong cây file branch đã rà soát ở snapshot d54aa629...; không được ghi là file hiện hữu cho đến khi kiểm tra lại.
3. `WFS_JSON_PARSER_DECISION.md` là hồ sơ quyết định parser và tiến độ các gate; parser/validators thực tế nằm trong `main/wfs/`.
4. `STORAGE_DESIGN.md` là thiết kế storage baseline; không được hiểu là LittleFS mount, A/B manager hay power-loss recovery đã được triển khai.
4. esp_lcd_gc9a01 probe ở nhánh thử nghiệm riêng; không phải dependency main branch.
5. NimBLE, LittleFS runtime, NVS bootstrap/active-slot store usage, partition A/B, Wi-Fi weather client và renderer chưa được tích hợp trong main firmware chỉ vì chúng nằm trong kiến trúc mục tiêu hoặc dependency lock. NVS backend adapter đã có source + host/ESP-IDF build pass nhưng chưa được gọi từ application.
6. web/glyph-atlas.js có trong repo nhưng chưa được nạp bởi index.html; không được coi là runtime feature đang hoạt động.
7. Mọi thay đổi làm file inventory/dependency graph thay đổi phải cập nhật phần 15 trong cùng milestone hoặc ghi rõ report stale.

---

# 18. Snapshot và quy tắc cập nhật phần bổ sung

- Source snapshot được rà soát cho phần bổ sung này: d54aa62941d91b34ad36e1c01ae5f6d6e6246e7c.
- Branch: firmware/phase0-foundation.
- Ngày rà soát: 2026-11-29.
- Đây là bản đồ phụ thuộc tại snapshot nêu trên; không tự động phản ánh commit sau đó.
- Sau mỗi lần thêm thư viện, sửa idf_component.yml, dependencies.lock, main/CMakeLists.txt, script tags trong index.html hoặc thêm module firmware, phải cập nhật bảng quyết định và file dependency map.
- AI tiếp nhận phải kiểm tra HEAD hiện tại trước khi sửa code. Nếu source khác snapshot, source mới hơn là sự thật; cập nhật report sau khi kiểm tra.


## 15.8. Dependency lock hiện tại — component nào có mặt và component nào thực sự được dùng?

Tại snapshot d54aa62941d91b34ad36e1c01ae5f6d6e6246e7c, dependencies.lock có 26 component entries. Danh sách được resolve:

- chmorgan/esp-libhelix-mp3
- espressif/arduino-esp32
- espressif/cbor
- espressif/esp-dsp
- espressif/esp-modbus
- espressif/esp-serial-flasher
- espressif/esp-zboss-lib
- espressif/esp-zigbee-lib
- espressif/esp_diag_data_store
- espressif/esp_diagnostics
- espressif/esp_insights
- espressif/esp_modem
- espressif/esp_rainmaker
- espressif/esp_rcp_update
- espressif/esp_schedule
- espressif/esp_secure_cert_mgr
- espressif/jsmn
- espressif/json_generator
- espressif/json_parser
- espressif/libsodium
- espressif/mdns
- espressif/network_provisioning
- espressif/qrcode
- espressif/rmaker_common
- idf
- joltwallet/littlefs

**Cách hiểu chính xác:**
- Direct dependencies trong `main/idf_component.yml` gồm `espressif/arduino-esp32: 3.1.2` và `joltwallet/littlefs: 1.23.3`; ESP-IDF version constraint là `>=5.3`, CI đang build với IDF 5.3.2.
- Root `main/CMakeLists.txt` hiện khai báo `REQUIRES arduino-esp32 mbedtls littlefs`.
- Các entry còn lại là dependency được Component Manager resolve trong dependency graph; không được kết luận tất cả đều được link vào firmware binary hoặc API của chúng đã được gọi.
- `joltwallet/littlefs: 1.23.3` hiện là direct dependency trong `main/idf_component.yml`, được yêu cầu trong `main/CMakeLists.txt` và đã compile/link trong CI. Source hiện vẫn chưa có module mount/read/write LittleFS; đây không phải bằng chứng A/B storage đã được triển khai.
- espressif/jsmn có mặt trong lock graph nhưng source hiện chưa có manifest parser sử dụng jsmn.
- NimBLE không được khai báo như một direct dependency của main component hiện tại. Không ghi NimBLE là BLE stack đang chạy.
- esp_lcd_gc9a01 2.0.4 thuộc probe ở nhánh experiment riêng, không có trong main dependencies.lock tại snapshot này.

Khi đánh giá dependency thực tế, phải kiểm tra đồng thời idf_component.yml, dependencies.lock, main/CMakeLists.txt, compile/link output và source call sites.

## 15.9. Chi tiết từng frontend test

| Test file | Source/module được test | Fixture/helper liên quan | Thư viện |
|---|---|---|---|
| tests/frontend/wave-background.test.cjs | web/watch-face-catalog.js, hành vi wave của Elements Water khi có/không có custom background image | Không dùng binary fixture | Node built-in node:test, assert |
| tests/frontend/wfs-capabilities.test.cjs | web/device-compatibility.js validateCapabilities | tests/fixtures/wfs-v1-capabilities.json | Node built-in node:test, assert, fs, path |
| tests/frontend/wfs-chunk-size.test.cjs | web/device-compatibility.js validateChunkSize | Không cần fixture | Node built-in node:test, assert |
| tests/frontend/wfs-golden-package.test.cjs | Exporter trong web/app.js qua harness; envelope/header/CRC/SHA và layout package no-image | golden design JSON + golden .wfs | Node built-in node:test, assert, fs, path, crypto |
| tests/frontend/wfs-image-package.test.cjs | Exporter và asset serialization cho package có một ảnh | image design JSON, capabilities JSON, image golden .wfs | Node built-in node:test, assert, fs, path, crypto |
| tests/frontend/wfs-multi-image-package.test.cjs | Exporter và asset offsets/dedup/serialization nhiều ảnh | multi-image design JSON, capabilities JSON, multi-image golden .wfs | Node built-in node:test, assert, fs, path, crypto |

## 15.10. Danh sách đầy đủ file đang được Git track tại snapshot

Danh sách dưới đây là inventory chính xác của branch tại snapshot nêu trên. Nếu HEAD thay đổi, phải lấy lại Git tree trước khi khẳng định danh sách vẫn còn đầy đủ.

**CI và cấu hình gốc**
- .github/workflows/firmware-build.yml
- .github/workflows/firmware-host-tests.yml
- .github/workflows/frontend-tests.yml
- .gitignore
- .vscode/extensions.json
- CMakeLists.txt
- README.md
- dependencies.lock
- sdkconfig.defaults

**Firmware**
- main/CMakeLists.txt
- main/app_main.cpp
- main/idf_component.yml
- main/include/board_config.h
- main/wfs/wfs1_package_reader.cpp
- main/wfs/wfs1_package_reader.h

**Frontend**
- index.html
- web/app.js
- web/device-compatibility.js
- web/device-profile.js
- web/glyph-atlas.js
- web/styles.css
- web/template-studio.css
- web/template-studio.js
- web/watch-face-catalog.js

**Shared schemas và ví dụ**
- shared/schemas/device-profile.schema.json
- shared/schemas/watch-face-project.schema.json
- shared/schemas/watch-face.schema.json
- shared/schemas/wfs-v1-capabilities.schema.json
- shared/schemas/examples/minimal-watch-face-project-v1.json
- shared/schemas/examples/minimal-watch-face-v1.json

**Tests**
- tests/firmware/wfs1_package_reader_test.cpp
- tests/fixtures/wfs-v1-capabilities.json
- tests/fixtures/wfs-v1-golden-design.json
- tests/fixtures/wfs-v1-golden-image-design.json
- tests/fixtures/wfs-v1-golden-image.wfs
- tests/fixtures/wfs-v1-golden-multi-image-design.json
- tests/fixtures/wfs-v1-golden-multi-image.wfs
- tests/fixtures/wfs-v1-golden.wfs
- tests/frontend/wave-background.test.cjs
- tests/frontend/wfs-capabilities.test.cjs
- tests/frontend/wfs-chunk-size.test.cjs
- tests/frontend/wfs-golden-package.test.cjs
- tests/frontend/wfs-image-package.test.cjs
- tests/frontend/wfs-multi-image-package.test.cjs
- tests/helpers/wfs-exporter-harness.cjs
- tests/tools/generate-wfs-v1-golden-image.cjs
- tests/tools/generate-wfs-v1-golden-multi-image.cjs
- tests/tools/generate-wfs-v1-golden.cjs

**Tài liệu**
- docs/PROJECT_HANDOFF_REPORT.md
- docs/phase0/BOARD_CONFIGURATION.md
- docs/phase0/DISPLAY_BENCHMARK.md
- docs/phase0/HARDWARE_BOOT_CHECKLIST.md
- docs/phase0/HARDWARE_PREFLIGHT.md
- docs/phase0/PHASE0_STATUS.md
- docs/phase0/WFS_JSON_PARSER_DECISION.md
- docs/phase0/WFS_V1_AUDIT.md

**Long-term vision**
- long_term_vision/IDEA_TEMPLATE.md
- long_term_vision/README.md
- long_term_vision/rendering/FONT-001-shared-bitmap-font-assets.md
- long_term_vision/rendering/RENDER-001-shared-javascript-watch-face.md

Tổng cộng tại snapshot gốc: **60 file được Git track**. Gate A bổ sung 3 file và Gate B bổ sung thêm 3 file, nên inventory hiện tại là **66 file** (không tính file sinh ra local hoặc nhánh experiment). Các file mới được liệt kê trong các addendum tương ứng bên dưới.


---

# Current implementation update — 2026-11-29

This addendum supersedes the older source snapshot for the files listed below. The original inventory and dependency analysis remain a historical snapshot; always inspect the current branch before acting.

## Source hardening completed after the review of the four Phase 0 files

Current source snapshot commit: `1d54a785285383dfdf50ef84efaa1820350b0bc7` on `firmware/phase0-foundation`; it includes the final app_main log label, board pin notes, CRC implementation and expanded host tests.

| File | Current change | Verification / remaining limit |
|---|---|---|
| `main/app_main.cpp` | Keeps the correct `void initArduino()` call; invokes `millis()` as a lightweight Arduino API smoke check; labels `vTaskSuspend()` as temporary Phase 0 behavior; logs the initial SPI bring-up frequency; documents the pinned 3.1.2 Bluetooth-memory policy. | Source/build verification pending in CI; no physical boot or runtime log yet. |
| `main/wfs/wfs1_package_reader.cpp` | Replaces bit-at-a-time CRC32 with a compile-time 256-entry IEEE table; compares payload lengths after widening both sides to `uint64_t`. The table is read-only and introduces no runtime heap allocation. | CRC reference-vector and golden-package host tests are scheduled in CI; no ESP32 timing measurement yet. |
| `main/wfs/wfs1_package_reader.h` | States that `PackageView` is non-owning and every pointer depends on the caller's input buffer; labels header `asset_count` as untrusted until manifest validation. | Documentation/source-level safety improvement; the future parser must enforce the rule. |
| `main/include/board_config.h` | Compile-time validation now rejects GPIO12–GPIO17 (SPI0/1 flash pins), out-of-range pins and duplicate assignments. Documents strapping, JTAG, USB, UART and RGB LED multiplexing. Initial display bring-up SPI is 20 MHz; 40 MHz is deferred to a later benchmark. | Compile-time checks only. GPIO2/8/9 reset-time levels, wiring, USB/UART conflicts and actual SPI stability still require hardware. |
| `tests/firmware/wfs1_package_reader_test.cpp` | Adds an independent bitwise CRC32 reference comparison over a deterministic 4,097-byte input, standard `123456789` vector and empty/null input cases. | Full host workflow must pass; the local isolated sanity harness is not a substitute for CI. |

## Important pinned-version correction: Arduino-ESP32 3.1.2 BLE memory

Do not apply newer Arduino core instructions blindly to the pinned 3.1.2 component.

- In 3.1.2, `initArduino()` has signature `void initArduino()`; it provides no return status.
- Its Bluetooth-memory release branch is guarded by `CONFIG_BT_ENABLED` and calls `btInUse()`.
- The pinned 3.1.2 `cores/esp32/esp32-hal-bt.c` weak `btInUse()` implementation returns `true` by default on ESP32-C3, so the default policy retains BT memory unless another component overrides it.
- The newer `esp32-hal-alloc-ble-mem.h` marker-header advice belongs to newer core revisions and is not present at the same path in the pinned 3.1.2 tree checked for this review.
- Before enabling direct NimBLE or upgrading Arduino-ESP32, inspect the exact component source, resolved sdkconfig, symbol overrides and link output again.

Pinned source:
- https://github.com/espressif/arduino-esp32/blob/3.1.2/cores/esp32/esp32-hal-misc.c
- https://github.com/espressif/arduino-esp32/blob/3.1.2/cores/esp32/esp32-hal-bt.c

## Current verification state

- Source changes are committed on `firmware/phase0-foundation`.
- An isolated host sanity harness for the table-driven CRC algorithm and board GPIO constexpr checks passed with C++17 strict warnings. This is only a supplementary check; it did not execute the repository's complete golden-fixture host test suite.
- Full WFS1 C++ host tests: **PASS**, GitHub Actions run https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223016665 on commit `1d54a785285383dfdf50ef84efaa1820350b0bc7`. It passed all three golden packages, malformed-header cases and CRC32 reference cases under C++17 strict warnings.
- ESP-IDF firmware build: **PASS** for the functional changes on runs https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46222874063 (commit `50bd3bc45c6716a93df339df8f6d5e8460eba010`) and https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46222790895 (commit `a91453aea87a74d61abcd90236bab666cc027f89`). The final app_main/log-label commit also passed run https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46222952462 (commit `1ec5a29908c5606a38d7e26fc4b70787b6f30641`); the board-header documentation-only code commit passed run https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46222948206.
- No hardware is connected. GPIO strapping, actual SPI transfers at 20 MHz, panel output, Arduino runtime startup, flash JEDEC capacity and BLE behavior remain BLOCKED / NOT TESTED.
- Gate A JSON syntax validation is implemented and host-tested; all three golden package manifest spans pass syntax validation in run https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223361245. The ESP-IDF build that includes the validator source is still pending. Gate B manifest semantics are implemented. Gate C host boundary tests and ASan/UBSan pass; target resource measurements remain blocked.



## Gate A implementation addendum — 2026-11-29

Source/test snapshot: `8bc0125787e813b17bbe5266d1c7b0c4acbb36b6` on `firmware/phase0-foundation`.

Three new tracked files:
- `main/wfs/wfs1_json_validator.h` — bounded syntax-validation API and error/result types.
- `main/wfs/wfs1_json_validator.cpp` — allocation-free JSON grammar, UTF-8, escape, surrogate and number validation; maximum nesting depth 8.
- `tests/firmware/wfs1_json_validator_test.cpp` — host tests for valid/invalid grammar, Unicode, UTF-8, number syntax, trailing bytes and depth limits.

Integration updates:
- `main/CMakeLists.txt` now compiles `wfs1_json_validator.cpp` into the ESP-IDF component.
- `.github/workflows/firmware-host-tests.yml` compiles/runs the standalone JSON tests and links the validator into the golden-package host tests.
- `tests/firmware/wfs1_package_reader_test.cpp` validates the manifest JSON span of all three golden WFS1 packages.
- `docs/phase0/WFS_JSON_PARSER_DECISION.md`, `WFS_V1_AUDIT.md` and `PHASE0_STATUS.md` track Gate A.

Verification:
- Initial syntax suite passed: https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223301344.
- Golden-package integration + syntax suite passed: https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223361245.
- The first integration attempt failed because the host package-reader compile command did not yet link `wfs1_json_validator.cpp`; the workflow was corrected, and the subsequent run above passed.
- ESP-IDF build including the new validator source was still in progress at the time of this report update: https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223298365. Do not mark it PASS until complete.

Scope boundary:
- Gate A validates JSON syntax only. It does not extract WFS manifest fields, reject duplicate contract keys, validate versions/types, verify layout or asset hashes, or validate asset offsets/ranges/counts.
- Duplicate object keys are valid JSON syntax. The WFS-specific semantic parser in Gate B must reject duplicate recognized contract keys, including keys whose JSON escape spellings decode to the same name.
- The current tracked-file count after Gate A was 63, up from the original 60-file snapshot. Gate B has since added the manifest validator source/header and its host test; the current count is 66.


## Gate B handoff update — 2026-11-29

Gate B now has a bounded C++ manifest validator in `main/wfs/wfs1_manifest_validator.h/.cpp`, plus `tests/firmware/wfs1_manifest_validator_test.cpp`. It validates the exact manifest/asset-record fields, rejects unknown and duplicate keys (including ASCII escaped aliases), checks versions/profile/capabilities, verifies layout and per-asset SHA-256, checks dimensions and RGB565 byte lengths, matches header asset count, and requires contiguous asset-data offsets. Asset records are stored in caller-provided bounded scratch; the validator itself does not allocate heap memory.

Verification:
- Host tests PASS: [run 46232466217](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46232466217).
- ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 build PASS: [run 46232233451](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46232233451).
- Section 5 now links all **69 tracked files** and explicitly notes that Meta/Gemini need file contents or a review bundle because their current environments cannot open GitHub links directly.

Not yet integrated into the transfer/apply flow. Layout schema/reference validation, ESP-IDF SHA callback wiring, target memory/stack/CPU measurements, storage and physical hardware tests remain pending.


## Gate C handoff update — 2026-11-29

Gate C đã được mở rộng và có bằng chứng host CI. Snapshot mã nguồn test: `3e68eb285129509dcf361d289c0cfae53be22beb`.

### C1 — kiểm tra sát giới hạn

- Manifest đúng 8.192 byte được chấp nhận; 8.193 byte bị từ chối.
- 16 asset với scratch đúng 16 record được chấp nhận; scratch 15 record bị từ chối.
- 17 asset bị từ chối theo giới hạn giao thức.
- `designId` và `assetId` kiểm tra độ dài 64/65 ký tự.
- `name` kiểm tra 80/81 Unicode code point, bao gồm emoji surrogate pair ở đúng biên.

### C2 — dữ liệu bất thường và trạng thái sau lỗi

- Kiểm tra mọi tiền tố bị cắt (từ 1 byte đến trước byte cuối) của một manifest hợp lệ; tất cả phải bị từ chối do JSON chưa hoàn chỉnh.
- Chạy 100 vòng lỗi hash → thành công bằng cùng một workspace. Khi lỗi, output view và scratch record phải được xóa; lần gọi hợp lệ kế tiếp phải thành công.
- CI compile/run manifest tests với AddressSanitizer và UndefinedBehaviorSanitizer. Strict host suite và sanitizer đều PASS tại run [46235252396](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46235252396).

### C3 — chưa thể kết luận

- Chưa đo stack high-water, heap free/largest block, thời gian xử lý trường hợp lớn nhất hoặc chi phí callback mbedTLS trên ESP32-C3.
- Không dùng kết quả host để suy ra tài nguyên runtime trên chip. C3 hiện **BLOCKED** do chưa có board.
- Gate C chưa đóng hoàn toàn; layout validator cũng cần có bộ boundary/adversarial riêng trước khi tích hợp đường verify package đầy đủ.

Các cập nhật trạng thái tiếng Việt mới nhất nằm trong `docs/phase0/PHASE0_STATUS.md`, `docs/phase0/WFS_JSON_PARSER_DECISION.md` và `docs/phase0/WFS_V1_AUDIT.md`. Các addendum tiếng Anh cũ trong hồ sơ vẫn cần được hợp nhất trong một đợt biên tập riêng; không nên coi chúng là nguồn trạng thái mới hơn phần cập nhật này.


## Layout contract audit update — 2026-11-29

Đã đối chiếu `watch-face.schema.json`, `WfsDeviceCompatibility.errors()` và đường xuất `serializeDesign() → buildWfsPackage()`. Kết luận quan trọng:

- Schema cho phép 14 loại object, nhưng upload compatibility hiện chỉ chấp nhận 8 loại: text, digital-clock, analog-clock, date, weather, shape, image và wave.
- Object lồng nhau qua `children` không được hỗ trợ; `children` không rỗng bị frontend chặn.
- Firmware layout validator phải theo upload-compatible subset, không theo toàn bộ schema.
- Image object được rasterize RGB565LE; exporter thay `assetId` gốc bằng package asset ID và có thể deduplicate để nhiều object cùng tham chiếu một manifest asset.
- **Contract gap đã xác nhận và đã vá phía frontend:** schema cho phép root `metadata` chứa JSON tùy ý, Gate A chỉ chấp nhận nesting tối đa 8, exporter serialize toàn bộ design. `WfsDeviceCompatibility.errors()` hiện đo nesting của đúng chuỗi JSON sẽ gửi và từ chối depth >8. Test depth 8/9 PASS tại frontend run [46235728467](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46235728467). Firmware layout validator vẫn phải thực thi cùng giới hạn.
- Trước khi viết layout parser, giữ giới hạn nesting 8 ở cả frontend và firmware. Metadata trong project lưu trên trình duyệt không bị xóa hoặc âm thầm loại khỏi package; chỉ bị chặn nếu vượt giới hạn.

Chi tiết và nguồn đã kiểm tra nằm trong `docs/phase0/WFS_V1_AUDIT.md`, mục 8. Chưa có layout validator code trong bước audit này.

## Gate D handoff update — 2026-11-29

Layout structural validation has been implemented in:

- `main/wfs/wfs1_layout_validator.h`
- `main/wfs/wfs1_layout_validator.cpp`
- `tests/firmware/wfs1_layout_validator_test.cpp`

The firmware validator checks the root/canvas contract, profile and manifest identity, eight supported object types, unique object IDs, required transforms, selected type-specific requirements, image asset references, deduplicated references, unused assets and exact required-capability parity. It retains offsets into the original package bytes through caller-owned workspace records; the package and workspace must outlive the returned view.

Host CI run [46237199584](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199584) passed package-reader, manifest, layout and JSON syntax suites, including layout AddressSanitizer/UndefinedBehaviorSanitizer execution.

**Important boundary:** this is only the first structural pass. Nested style/text/hand/render-hint/wave constraints and full frontend compatibility semantics remain to be implemented. The package-level Verify orchestrator, ESP-IDF mbedTLS callback, target resource measurements, BLE/storage/apply and physical hardware validation remain pending. ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 build also passed on run [46237199504](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199504), source snapshot `e2b3228b0aca2359d044da9decc778c7ec918982` (compile/link only).

The earlier file inventory snapshot listed 66 tracked files. Three new layout-validator files bring the tracked-file count to 69. A recursive Git tree check at commit `5591cb95a10909b139336959fee6d9018f21e6c2` confirmed 69 tracked files with no truncation.

## Gate D.1 handoff — waveConfig semantic validation

Firmware no longer treats `waveConfig` as an opaque JSON value. It now validates the exact supported key allowlist, duplicate keys, integer/number/boolean types, numeric boundaries and #RRGGBB colors against the current frontend compatibility rules. Host run [46237877269](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237877269) passed all current host suites, including AddressSanitizer/UndefinedBehaviorSanitizer layout tests. ESP-IDF build for source snapshot `a4601c041ce5a3ba7876b41d048e23533e86240f` was still running when this note was written. Style/textStyle, handConfig, format-token and renderHints validation remain pending.



## Gate D.2 handoff — dataBinding format checks

Firmware `dataBinding` validation now retains and checks the optional format string. Digital-clock tokens are restricted to `HH`, `mm`, `ss`; date tokens to `YYYY`, `ddd`, `MMM`, `MM`, `DD`. Unsupported alphabetic tokens are rejected. Weather format behavior remains aligned with the frontend, while source/type pairing is enforced after object parsing. Host strict + ASan/UBSan run [46238463909](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46238463909) passed. ESP-IDF build run [46238346336](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46238346336) was still running when this update was written. `style`, `textStyle`, `handConfig` and `renderHints` remain open; no Verify/BLE/storage/apply integration or hardware testing is claimed.


## Gate D.3 handoff — textStyle validation

The firmware layout parser now validates nested `textStyle` fields with a bounded parser. The supported subset includes safe fonts, text alignment, font size, weights 400/600, scaleX/scaleY and RGB hex fill; unsupported custom metrics and advanced glyph styling are rejected unless they match the frontend's neutral defaults. Unknown and duplicate nested keys are rejected. Host strict + ASan/UBSan run [46239393613](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239393613) passed. ESP-IDF build [46239393690](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239393690) was still running when this update was written. `style`, `handConfig`, `renderHints`, package-level Verify, BLE/storage/apply integration and target resource measurements remain pending.


## Gate D.4 handoff — style validation

A bounded firmware parser now checks `style` fields, colors, numeric limits and renderer-specific combinations. It rejects active backgroundColor, non-shape strokes, non-shape fills without textStyle.fill, and nonzero cornerRadius except for rounded rectangles. Host strict + ASan/UBSan run [46239587425](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239587425) passed. ESP-IDF build [46239570838](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239570838) was still running when this update was written. `handConfig` and `renderHints` remain open; package Verify and runtime integration are not yet connected.


## Gate D.5/D.6 handoff — renderHints and handConfig

Firmware now validates `renderHints` allowlisted keys and value types/ranges, rejecting unsupported antialias/bitmap requirements. `handConfig` is parsed field-by-field for hour/minute/second hand geometry, colors, visibility, center cap and ring/tick flags; non-empty handConfig is restricted to analog clocks. Host strict + ASan/UBSan run [46239855116](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239855116) passed. ESP-IDF build [46239795781](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239795781) completed successfully for the D.5/D.6 source snapshot; this is compile/link evidence only. Package Verify, mbedTLS callback, runtime resource measurements, BLE/storage/apply integration and physical-board tests remain pending.


## Gate D.7 handoff — clock modes and text content

The layout validator parses `clockMode`, `timeFormat`, `showSeconds` and `showAmPm` with the accepted clock pairings and AM/PM rules from the browser compatibility gate. It also limits decoded `text` to 256 printable ASCII characters while allowing JSON-escaped printable ASCII. D.7 host strict + ASan/UBSan passed in [46243093373](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243093373); ESP-IDF build passed in [46243007109](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243007109).


## Gate E handoff — complete WFS1 package verification

A read-only package-level orchestrator now runs the three validation layers in order: WFS1 envelope/integrity → manifest and asset validation → layout/object validation. It stops at the first failure, exposes the failed stage plus the underlying typed error, and leaves the output view empty on failure. The function does not allocate memory, modify package bytes or write to storage. Caller-provided scratch arrays and original package bytes must remain alive while the returned non-owning view is used.

Acceptance tests run all three golden WFS packages end-to-end and exercise envelope, manifest scratch and layout scratch failures, exact diagnostics, cleared output and repeated workspace reuse through failure→failure→success. A further deterministic mutation stress suite applies 768 truncation, bit-flip, byte-change and append mutations across the golden packages, asserting output clearing on failure and cross-layer invariants on success. Host strict + ASan/UBSan run [46243093373](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243093373) passed. ESP-IDF build [46243007109](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243007109) passed for source snapshot `adb42878ef23d58258e39c3c1ce0de1835ae5bd8` (compile/link only).

Implementation: [package verify header](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_package_verify.h), [package verify implementation](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_package_verify.cpp), [pipeline tests](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/firmware/wfs1_package_verify_test.cpp).

The ESP-IDF SHA adapter now uses the pinned mbedTLS 3 `mbedtls_sha256()` API. The earlier `mbedtls_sha256_ret()` call failed compile and was corrected; the adapter is included in the passing ESP-IDF build. A SHA-256("abc") known-answer smoke test is wired into the temporary `app_main` smoke path, but it has not yet been run on physical hardware. Compile-time ESP32-C3 ABI assertions confirm 3,392 bytes for the maximum caller-owned manifest/layout scratch arrays; package input, descriptors and task stack are excluded. Target stack/heap/CPU measurements and coverage-guided fuzzing remain open. Verify is not yet connected to BLE transfer, storage or apply. No hardware test is claimed.


## Gate E.1 handoff — streaming WFS package verification

A memory-budget review found that the first package verifier required a pointer to the entire WFS package. That is unsuitable for ESP32-C3 when image assets can be much larger than the RAM available for verification. The original contiguous-buffer `verify_package()` remains useful for host/reference tests, but the target-facing entry point is now `verify_package_source()`.

`PackageSource` supplies a bounded random-access read callback. `parse_package_source()` validates the header and streams the envelope SHA-256 through a fixed I/O scratch buffer, then loads only the bounded manifest and layout JSON. Asset bytes remain in the source. `validate_manifest_stream()` hashes the layout and each asset by source range, and the layout validator operates on the bounded metadata buffers. The pipeline preserves the same stage diagnostics and output-clearing behavior as the memory-backed version.

The ESP-IDF adapter uses incremental mbedTLS SHA-256 operations. The temporary boot smoke path contains a known-answer test for SHA-256("abc"), including a one-byte-chunk source path; this test has not been executed on hardware. The compile-time ESP32-C3 workspace assertion is **28,480 bytes** (manifest 8,192 + layout 16,384 + I/O 512 + asset/object records 3,392), excluding source storage, descriptors and stack.

Host strict + ASan/UBSan run [46244319225](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244319225) passed streaming golden-package tests, source bounds/read failures, payload digest validation, per-asset and layout hash mismatch cases, workspace reuse, all prior validator suites and 768 deterministic mutations. ESP-IDF build [46244241620](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244241620) passed for source snapshot `59dcc1a56f797c300db6f78826980541f519d4e3` (compile/link only).

Files: [package source contract](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_package_source.h), [streaming package reader](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_package_reader.cpp), [streaming manifest validator](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_manifest_validator.cpp), [streaming Verify orchestrator](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_package_verify.cpp).

Still open: implement a LittleFS-backed `read_at` adapter, test real file reads and interrupted reads, execute the SHA known-answer test on hardware, measure target stack/heap/CPU/read latency, then connect Verify to BLE staging. No storage adapter, BLE transfer, apply/rollback or physical-board test is claimed yet.


## Gate E.2 handoff — POSIX/VFS file-backed source

A generic POSIX file-descriptor adapter is now available for a future ESP-IDF VFS-backed staging file. `init_posix_fd_package_source()` obtains file length with `fstat` and exposes exact random-access reads using `pread()` (not `lseek()+read()`), preserving the shared file position. It loops over partial reads, retries `EINTR`, and treats unexpected EOF as failure. It does not own the fd; both fd and context must outlive verification. The same descriptor must not be used concurrently because its file position is shared.

Host strict + ASan/UBSan run [46244718192](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244718192) passed the POSIX source unit tests and the complete WFS streaming verifier against a host temporary file. ESP-IDF build [46244619863](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244619863) passed with the source adapter compiled into the main component.

Implementation: [POSIX source header](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_posix_package_source.h), [POSIX source implementation](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_posix_package_source.cpp), [unit tests](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/firmware/wfs1_posix_package_source_test.cpp).

Boundary: this is generic POSIX/VFS evidence, not a LittleFS-on-board test. A real LittleFS mount/read, target read latency, power-loss/recovery behavior and target SHA known-answer execution remain blocked until hardware is available. No BLE transfer, storage lifecycle or apply/rollback integration is claimed.


**Source immutability contract:** the backing package must not change from verification start until all returned views are discarded. The POSIX fd must be exclusively owned by the verifier; no concurrent readers/writers or other writer descriptors may mutate the backing file. The adapter does not provide locking.

## Gate E.3 handoff — LittleFS dependency

The storage direction is LittleFS for files and NVS for small metadata. The project now pins `joltwallet/littlefs: 1.23.3` as a direct dependency in `main/idf_component.yml`, explicitly requires `littlefs` in `main/CMakeLists.txt`, and has an updated `dependencies.lock` with LittleFS listed as direct. ESP-IDF 5.3.2 build [46245033985](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46245033985) passed with the component compiled and linked.

The LittleFS component's POSIX/VFS layer matches the new file-descriptor package source adapter. ESP-IDF's filesystem guide recommends LittleFS for general embedded use, citing power-failure resilience, dynamic wear levelling and low RAM requirements; the component documents VFS/POSIX as its intended use path. See [ESP-IDF filesystem guide](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32c3/api-guides/file-system-considerations.html) and [LittleFS component 1.23.3](https://components.espressif.com/components/joltwallet/littlefs/versions/1.23.3/readme).

This is not yet a mounted filesystem. No partition table or label has been committed, and no format or storage lifecycle code exists. Any future mount must set `format_if_mount_failed=false`. Partition sizing is blocked until actual flash capacity is recorded from `esptool --chip esp32c3 -p PORT flash-id`; CI's default partition size is not hardware evidence.


## Gate E.4 handoff — POSIX staging writer

A bounded POSIX file-descriptor writer is now available. It accepts an already-open empty writable regular file, writes sequential chunks with `pwrite`, completes partial writes, retries `EINTR`, rejects offset gaps/overlaps and oversize chunks, and fails closed after an I/O error. Finalization requires the exact expected byte count, calls `fsync`, and checks the final size with `fstat`. The caller closes the fd and checks the close result before reopening read-only for streaming Verify.

The chosen initial ACK boundary is explicit: ACK only after a full `write_posix_package_chunk()` succeeds. There is no `fsync` per BLE-sized chunk, so an ACK is not a power-loss durability guarantee. The first transfer protocol does not resume after reboot; interrupted staging is discarded, while the active face remains untouched. A successful final `fsync` is required before Verify. Durable resume would need persistent sequence checkpoints and a different sync policy.

Host strict + ASan/UBSan [46246004946](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46246004946) passed writer edge cases and an end-to-end file pipeline using 216-byte simulated BLE chunks, finalization, read-only reopen and streaming package verification. ESP-IDF build [46245814209](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46245814209) passed with the writer and LittleFS dependency compiled/linked.

Implementation: [writer header](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_posix_package_writer.h), [writer implementation](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/main/wfs/wfs1_posix_package_writer.cpp), [writer tests](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./blob/firmware/phase0-foundation/tests/firmware/wfs1_posix_package_writer_test.cpp).

Not yet implemented or proven on hardware: actual LittleFS staging file lifecycle, power-loss cleanup, slot rename/commit, target timing/flash wear, BLE transfer manager and runtime ACK handling.


---

## Repository audit update — 2026-11-29

A branch review found that the handoff had progressed through Gate E.4, while older Phase 0 status/audit introductions still described only the envelope/manifest prototype. The Phase 0 status and WFS audit documents have now been reconciled to distinguish implemented source from unimplemented runtime integration.

### Confirmed source inventory

- WFS1 envelope reader, bounded JSON validator, manifest/assets validator, layout validator and Verify orchestrator are present.
- Streaming verification is the target-facing path; full contiguous package verification remains a reference/host path.
- Incremental mbedTLS SHA-256 adapter is registered in the main ESP-IDF component.
- POSIX/VFS source adapter uses `pread()` for bounded random-access reads. The descriptor and source bytes must remain alive/immutable for the returned views' lifetime.
- POSIX staging writer performs bounded sequential `pwrite()`, final `fsync()` and size verification. It does not own/close the descriptor.
- LittleFS 1.23.3 is directly pinned and linked. It is not yet mounted; no partition or flash-backed runtime test exists.

### Writer correctness follow-up

The staging writer was hardened to reject `O_APPEND` descriptors. Such descriptors are incompatible with the exact-offset positional-write contract. A new error value and regression test were committed:

- `b1ad207` — error enum
- `0a6ba37` — reject append mode
- `0be729e` — regression test

CI for these commits had not reported a result at the time of this update. The previous Gate E.4 green host and ESP-IDF workflows predate the change.

### Remaining storage implementation

1. Verify the new append-mode rejection with strict host tests and ASan/UBSan, then rebuild ESP-IDF.
2. Add LittleFS mount/init with formatting disabled on mount failure.
3. Implement staging-file lifecycle and cleanup after reset.
4. Implement inactive A/B slot preparation, verification, promotion and crash-consistent active-slot metadata.
5. Add host fault-injection tests for every transition; then validate actual LittleFS behavior on the board.
6. Integrate BLE Stop-and-Wait only after storage lifecycle and ACK boundaries are tested.

Partition sizing is intentionally blocked until the actual flash capacity is read with `esptool --chip esp32c3 -p PORT flash-id`. No hardware validation is claimed.


---

# Security policy update — 2026-11-29

The device is intended for private personal use, with a possible second unit for a family member. Do not treat it as a commercial/high-risk product. The accepted priority order is reliability and recovery first, then low RAM/Flash/CPU/power use, maintainability, and finally practical baseline protection.

Read `docs/security/SECURITY_DESIGN.md` for the full policy. In short: BLE stays off after boot and outside explicit user-initiated sessions; keep its command surface small; validate command/state/sequence/length; validate WFS before activation; preserve the active face on failures; do not introduce secrets without a real requirement. Pairing/bonding and link encryption may be evaluated during BLE integration only if the selected stack provides them without disproportionate complexity or resource cost. If not enabled, document the limited exposure during the short transfer window.

Secure Boot V2, Flash Encryption, NVS Encryption, irreversible eFuse provisioning/debug lockdown, signed WFS packages and complex key infrastructure are deferred. Do not burn eFuses or enable irreversible production settings during ordinary development. Existing CRC/SHA-256 checks are integrity checks, not proof of package authorship.

This policy is a design decision only. BLE session authorization, storage recovery, runtime resource use and all physical-board behavior remain unverified until implemented and tested. Do not claim security completion from host tests or compile-only CI.


## Storage implementation update — two-copy metadata store

The portable two-copy metadata state machine now exists in `main/storage/active_face_metadata_store.h/.cpp`. It uses two backend copy indexes, independently validates records, rejects backend read errors as distinct from missing keys, selects records with wrap-safe generations, writes only the non-selected copy, commits, and verifies by reading back. The initial generation is 0; subsequent saves must be exactly current generation + 1 (uint32 wrap supported).

Host fake-backend tests cover initialization, alternating copies, one-invalid-copy recovery, both-invalid rejection, read/write/commit failures, readback corruption and generation wrap. The fake backend models pending writes until commit. The ESP-IDF NVS adapter now exists in `main/storage/nvs_active_face_metadata_backend.*` and passes host strict/ASan/UBSan tests plus ESP-IDF 5.3.2 compile/link. Do not claim physical NVS persistence or power-fail safety yet. NVS initialization/erase remains owned by application bootstrap, not this adapter or the portable store. Follow `docs/phase0/STORAGE_DESIGN.md` for the contract and evidence boundary.


## 0.7. Inactive-slot staging implementation slice — 2026-11-29

New files:
- `main/storage/face_package_stager.h/.cpp`
- `tests/firmware/face_package_stager_test.cpp`
- `.github/workflows/face-staging-tests.yml`

The helper chooses A for first install, otherwise the slot opposite the active metadata slot. It writes only to that slot's `.part` file using the existing `PosixFdPackageWriter`, finalizes and reopens read-only, passes a `PackageSource` to a verification callback, and publishes to the inactive `.wfs` path only after callback success. Failed verification and explicit abort remove only the temporary file. Existing active face is not modified.

This is intentionally only the file-staging/publication slice. It does not yet extract verified design metadata, call `NvsMetadataSession::save()`, or change the active-face selection. The next integration step must derive design ID and package digest from the verified package view, create generation + 1 metadata, and save NVS only after publication. A save failure must leave the old metadata selection unchanged; the newly published file then remains an unselected inactive/orphan candidate until recovery logic handles it.

Host tests and CI must be checked for the final commit before reporting PASS. No LittleFS target runtime, power-loss durability, or hardware behavior is claimed.


---

# Rendering parity audit and plan update — 2026-11-29

**New normative requirement:** A device-supported watch face must render on ESP32-C3 according to the same visual rules as the Watch Face Studio device preview. The goal is identical deterministic 240×240 RGB565 framebuffer output for the exact-match subset, not merely similar object layout or approximate appearance. Physical panel appearance may still vary; unexplained digital framebuffer differences are not acceptable.

## Repository audit result

The current branch was source-inspected on 2026-11-29. The rendering path has **not** been implemented end-to-end:

- Web preview in `web/app.js` is mixed: `renderCanvas()` builds DOM/CSS objects; analog clock and shape previews use SVG; wave preview uses Canvas 2D; text depends on browser font facilities. This is a browser preview, not a shared deterministic pixel renderer.
- Web design data and WFS1 exporter exist. WFS1 carries a binary header, JSON manifest/layout and binary image assets. The package format alone does not guarantee identical rendering semantics.
- Firmware contains WFS1 package reading, bounded JSON/manifest/layout validation, streaming verification, LittleFS/storage and staging components. Those components validate and store designs; they do not rasterize them.
- No design-to-render runtime adapter, firmware scene renderer/rasterizer, GC9A01 watch-face drawing integration, shared font reader, or Web/native golden-framebuffer comparison suite was found in the current `main/` and `tests/` inventories.
- `main/CMakeLists.txt` currently registers storage and WFS validation/verification sources, not a renderer/display pipeline.
- Existing `RENDER-001` and `FONT-001` are long-term exploratory ideas, not implemented functionality.

**Conclusion:** Existing progress is not wasted. WFS1 framing, validation, storage, metadata and staging remain useful foundations. However, the project has not yet reached the rendering/parity work. The production renderer must not be implemented from the earlier assumption that approximate object recreation is sufficient.

## Updated technical direction

See `docs/handbook/RENDERING.md` for the normative requirement, audit, architecture, staged plan and acceptance criteria.

Preferred prototype: a small project-owned C/C++ rasterization core compiled to WebAssembly for the browser preview and native C++ for firmware/host tests. It must use a bounded API and must not depend on DOM, browser APIs or privileged device services. This is a candidate to validate, not a frozen decision: measure WASM size/integration and ESP32-C3 RAM, Flash, stack and CPU. If unsuitable, use separate renderers that conform to the same versioned Rendering Specification and pass the same golden-image tests.

Do not add an embedded JavaScript engine merely to achieve visual parity. Keep watch-face descriptions declarative. WFS1 remains the transport candidate; revise its schema/exporter only when the rendering feature matrix proves that required visual properties are missing or ambiguous.

## Revised execution order

1. Complete R0 source audit (recorded in `docs/handbook/RENDERING.md`).
2. R1: define the versioned Rendering Specification and feature support matrix across editor, schema, WFS1 exporter, firmware validator and renderer.
3. R2: build a small shared-core feasibility prototype and compare deterministic RGB565 output; make an evidence-based adopt/fallback decision.
4. R3: implement primitives, shared bitmap font assets, image sampling and exact alpha/color rules for the approved subset.
5. R4: route Web device preview through the shared core (or a conformant renderer); keep selection handles/editor overlays outside the device framebuffer.
6. R5: implement firmware Design Runtime and tile/scanline rasterizer, then connect the GC9A01 display adapter.
7. R6: integrate active-face loading, dynamic data and device behavior; benchmark and perform hardware visual tests.

Do not treat BLE upload, package validation, storage publication or an ESP-IDF compile as proof of rendering parity. Unsupported preview features must be editor-only or rejected for device upload with a clear reason.

## Evidence boundary

R0 is SOURCE-INSPECTED. R1–R6 are NOT STARTED. No firmware watch-face rendering, Web-vs-firmware framebuffer parity, GC9A01 visual output or hardware performance is claimed. Hardware checks remain BLOCKED until the board is available.
