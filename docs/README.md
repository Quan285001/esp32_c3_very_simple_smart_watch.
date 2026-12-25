# Project Technical Handbook — ESP32-C3 Smart Watch

> **Branch:** `firmware/phase0-foundation`  
> **Snapshot:** 2026-12-25  
> **Purpose:** Project-wide technical guide and navigation index.  
> **Evidence rule:** Source implementation, host tests, CI build/link, design proposals and hardware verification are separate evidence levels.

This is the canonical Markdown handbook for the repository. GitHub automatically generates heading anchors, so the table of contents links directly to each chapter. The handbook explains the project and points to authoritative engineering references; it does not replace source code, test logs or hardware evidence.

## Table of contents

- [01. Tổng quan dự án](#tổng-quan-dự-án)
- [02. Nguyên tắc và ưu tiên kỹ thuật](#nguyên-tắc-và-ưu-tiên-kỹ-thuật)
- [03. Phần cứng và cấu hình](#phần-cứng-và-cấu-hình)
- [04. Cấu trúc repository](#cấu-trúc-repository)
- [05. Kiến trúc phần mềm](#kiến-trúc-phần-mềm)
- [06. Luồng khởi động và vận hành](#luồng-khởi-động-và-vận-hành)
- [07. Watch Face Studio và WFS1](#watch-face-studio-và-wfs1)
- [08. Rendering parity: Web and ESP32](#rendering-parity-web-and-esp32)
- [09. Lưu trữ và phục hồi](#lưu-trữ-và-phục-hồi)
- [10. Kết nối và truyền dữ liệu](#kết-nối-và-truyền-dữ-liệu)
- [11. Tài nguyên, hiệu năng và năng lượng](#tài-nguyên-hiệu-năng-và-năng-lượng)
- [12. Kiểm thử và bằng chứng](#kiểm-thử-và-bằng-chứng)
- [13. Quy trình phát triển và bảo trì](#quy-trình-phát-triển-và-bảo-trì)
- [14. Quyết định kỹ thuật và lịch sử](#quyết-định-kỹ-thuật-và-lịch-sử)
- [15. Hướng dẫn Gemini, Meta và reviewer](#hướng-dẫn-gemini-meta-và-reviewer)
- [16. Thuật ngữ](#thuật-ngữ)

---

Sổ tay kỹ thuật mô tả mục tiêu, cấu trúc mã nguồn, kiến trúc, luồng dữ liệu, quyết định thiết kế, trạng thái triển khai và cách xác minh dự án.

**Đọc trạng thái trước khi kết luận.** Tài liệu phân biệt rõ phần đã có trong source, phần mới được build/test, phần chỉ là thiết kế và phần còn chờ phần cứng. Một bản thiết kế không phải bằng chứng triển khai.

**CHƯƠNG 01**

## Tổng quan dự án

Dự án xây dựng một đồng hồ thông minh cá nhân dựa trên ESP32-C3, màn hình tròn GC9A01 240×240 và ứng dụng Watch Face Studio chạy offline-first trên trình duyệt. Người dùng thiết kế mặt đồng hồ trên Web, đóng gói thiết kế, sau đó trong tương lai truyền gói đó đến firmware để hiển thị trên thiết bị.

### Mục tiêu sản phẩm

- Watch Face Studio hoạt động offline, không yêu cầu tài khoản hoặc dịch vụ cloud.

- Firmware nhẹ, ổn định, dễ bảo trì và tiết kiệm pin trên ESP32-C3 không có PSRAM.

- Thiết kế được xem trong Device Preview phải được tái tạo trên màn hình thiết bị với độ chính xác pixel cao nhất trong phạm vi tính năng được hỗ trợ.

- Quy trình truyền, xác minh, lưu trữ và áp dụng mặt đồng hồ phải có khả năng phục hồi; mặt đang hoạt động không bị phá hủy bởi gói lỗi.

### Phạm vi hiện tại

**Firmware**
PHASE 0 / R1 INTEGRATED PROTOTYPE

Startup, NVS/LittleFS boot selection, GC9A01 tile rendering, R1 WFS scene adapter, single-button Connectivity menu và BLE WFS v1 transfer đã được tích hợp trong source. Host tests và ESP-IDF CI là các mức bằng chứng riêng; phần cứng vẫn chờ kiểm thử.

**Web Studio**
SOURCE EXISTS

Ứng dụng HTML/CSS/JS và exporter WFS1; preview hiện chưa dùng shared raster core.

**Thiết bị**
HARDWARE PENDING

Boot, flash, panel, BLE và hiệu năng thực tế chưa được xác minh trên board trong giai đoạn này.

Nguồn: [README](../README.md) · [Project handoff report](PROJECT_HANDOFF_REPORT.md) · [Phase 0 status](phase0/PHASE0_STATUS.md)

**CHƯƠNG 02**

## Nguyên tắc và ưu tiên kỹ thuật

1. Độ ổn định và khả năng phục hồi: lỗi gói dữ liệu hoặc lỗi cập nhật không được làm mất mặt đồng hồ đang hoạt động.
2. Tiết kiệm tài nguyên: RAM, Flash, CPU, stack và năng lượng đều là ngân sách hữu hạn.
3. Dễ tìm, dễ hiểu, dễ sửa: module và tài liệu phải có trách nhiệm rõ ràng; không chia nhỏ hoặc trừu tượng hóa khi chưa có lợi ích thực tế.
4. Đúng bằng chứng: phân biệt source inspection, host test, CI build và kiểm thử phần cứng.
5. Không over-engineering: bảo mật ở mức cơ bản, thực dụng; chỉ thêm cơ chế phức tạp khi có nhu cầu cụ thể.
6. Không đóng băng giả định: công nghệ hoặc kiến trúc đang thử nghiệm phải được ghi là candidate cho đến khi có kết quả.

**Thứ tự ưu tiên:** hoạt động mượt và tin cậy → nhẹ tài nguyên và tiết kiệm pin → dễ bảo trì/phát triển → bảo vệ cơ bản phù hợp. Không hy sinh các ưu tiên đầu cho tính năng chưa chứng minh được giá trị.

Firmware mới được phát triển từ đầu trong repository này. Repository firmware cũ chỉ có thể dùng làm tài liệu tham chiếu phần cứng/cấu hình; không được sao chép hoặc kế thừa code và kiến trúc firmware cũ.

**CHƯƠNG 03**

## Phần cứng và cấu hình

| Thành phần | Thông tin | Trạng thái |
| --- | --- | --- |
| MCU | ESP32-C3, single-core RISC-V, tối đa 160 MHz, internal SRAM; không giả định có PSRAM. | Target |
| Board | ESP32-C3 DevKitM-1 | Target, cần xác minh board revision |
| Display | GC9A01, round 240×240, RGB565, SPI | Espressif panel driver + bounded tile adapter được tích hợp vào startup diagnostic; visual hardware check pending |
| SPI pins | SCLK GPIO4 · MOSI GPIO6 · CS GPIO7 · DC GPIO2 · RST GPIO3 | Provisional; kiểm tra strap/reset trên board |
| BOOT | GPIO9 | Phải giữ đúng hành vi boot/reset |
| MISO | Không dùng cho panel hiện tại | Optional / unused |

### Ràng buộc cần lưu ý

- GPIO12–17 gắn với SPI flash nội bộ, không dùng làm GPIO thông thường.

- GPIO2, GPIO8, GPIO9 có liên quan strapping; GPIO2 đang được dự kiến dùng làm DC và GPIO9 là BOOT. Phải đo mức điện áp lúc reset.

- GPIO18/19 liên quan USB D−/D+; GPIO20/21 UART0 RX/TX; GPIO4–7 cần xem xét multiplexing/JTAG và cấu hình board thực tế.

- Clock SPI 20 MHz là mức bring-up ban đầu được ghi trong board configuration; chưa phải kết quả benchmark tối ưu.

**Partition source đã được cấu hình cho flash 4 MiB:** factory app 1 MiB và LittleFS dùng phần còn lại. Board đã báo dung lượng flash 4 MiB trong phiên phát hiện trước; vẫn cần lưu lại full `flash-id` output và kiểm tra sdkconfig/partition table đã resolve trên máy trước khi flash. LittleFS chưa được provision/format và không tự format khi mount lỗi.

[Board configuration](phase0/BOARD_CONFIGURATION.md) · [Hardware preflight](phase0/HARDWARE_PREFLIGHT.md) · [Boot checklist](phase0/HARDWARE_BOOT_CHECKLIST.md)

**CHƯƠNG 04**

## Cấu trúc repository

Bản đồ dưới đây mô tả các khu vực chính. Luôn đối chiếu cây file thực tế của branch trước khi sửa; đây không phải danh sách đầy đủ mọi file.

```
/
├── README.md                 # Entry point ngắn cho GitHub
├── index.html                # Watch Face Studio entry
├── web/                      # Frontend logic, styles, compatibility, WFS export
├── shared/schemas/           # JSON schemas dùng chung
├── main/                     # ESP-IDF firmware component
│   ├── app_main.cpp          # Application entry / current smoke path
│   ├── include/              # Board configuration and public headers
│   ├── display/              # GC9A01 SPI adapter + bounded RGB565 tile serialization
│   ├── rendering/            # R1 tile raster core + WFS layout scene adapter
│   ├── runtime/              # Application lifecycle coordinator
│   ├── wfs/                  # WFS1 parsing, validation, verification, source adapters
│   └── storage/              # LittleFS, metadata, NVS session, staging primitives
├── tests/firmware/           # Host-side C++ tests
├── docs/
│   ├── README.md             # Project Technical Handbook (this book)
│   ├── handbook/             # Rendering specification and AI review brief
│   ├── archive/               # Historical handoff notes; not current source of truth
│   ├── phase0/               # Phase 0 specifications, audits and gates
│   ├── security/             # Lightweight security policy
│   └── PROJECT_HANDOFF_REPORT.md
├── long_term_vision/         # Future ideas, not an active backlog
└── .github/workflows/        # CI build and host-test workflows
```

### Frontend entry points

- `index.html` is the app entry, not a generated build output.

- `web/app.js` contains the application logic, preview construction and WFS package export path.

- `web/` also contains CSS, device compatibility logic and related frontend modules; inspect current imports before editing.

- No React/Vue/Vite build pipeline is assumed; the frontend is plain HTML/CSS/JavaScript.

### Firmware entry points

- `main/CMakeLists.txt` registers the firmware component sources and dependencies.

- `main/app_main.cpp` owns the current ESP-IDF application startup path.

- `main/wfs/` and `main/storage/` contain WFS validation and storage foundations; `main/rendering/` contains the initial bounded tile raster core. These are separate implementation slices, not a complete watch runtime.

[Repository root](../) · [Firmware component registration](../main/CMakeLists.txt) · [Frontend app source](../web/app.js)

**CHƯƠNG 05**

## Kiến trúc phần mềm

### Phân vùng trách nhiệm

**Watch Face Studio**
HTML · CSS · JS
Design model / editor

↓

**WFS1 exporter**
Header + JSON + binary assets

⇢

**Transport layer**
NimBLE GATT + WFS v1 transfer session (source-integrated; hardware pending)

↓

**Firmware WFS verifier**
Envelope · manifest · layout · hashes

↓

**WFS Layout Adapter + R1 Rasterizer**
WFS text/shape subset is adapted to bounded R1 scene records and rendered in tiles; unsupported features are rejected

↓

**GC9A01 display adapter**
Integrated into app_main; diagnostic fallback and validated active R1 face render through 32×32 RGB565 tiles. Physical panel output remains unverified.

Sơ đồ mô tả pipeline source hiện tại. Các giới hạn R1 và các kiểm thử phần cứng còn thiếu được nêu rõ bên dưới.

### Firmware boundaries

- **Application / Runtime Coordinator:** điều phối startup, lifecycle, degraded state và quyền bắt đầu transfer; không trực tiếp thực hiện thao tác phần cứng hoặc giao thức.

- **Runtime Coordinator:** state machine portable đã có host tests; app_main Phase 0 đã tích hợp các transition boot/platform/storage/display. Xem [Runtime Coordinator contract](phase0/RUNTIME_COORDINATOR.md).

- **WFS package layer:** đọc envelope, kiểm tra manifest/layout, xác minh hash; không vẽ màn hình.

- **Storage layer:** LittleFS/VFS adapter, NVS metadata session, read-only boot selection, staging writer/recovery, A/B inactive-slot publication và metadata commit được nối qua FaceInstallCoordinator/WfsFaceInstallStorage. Flash persistence và power-cut recovery vẫn cần kiểm thử thật.

- **Rendering layer:** R1 tile rasterizer, WFS layout-to-scene adapter và GC9A01 SPI/DMA adapter đã có trong main build. `app_main()` gửi static diagnostic scene làm fallback; khi boot selection tìm được custom face hợp lệ, firmware đọc lại package, xác minh digest/identity, adapt tập object R1 rồi render qua tile pipeline. Dynamic updates, asset rendering và visual hardware validation vẫn pending.

- **Connectivity:** NimBLE GATT server, WFS v1 dispatcher, stop-and-wait DATA, VERIFY/APPLY/ABORT và Menu → Connectivity đã tích hợp trong source. BLE OFF sau boot; phone/browser interoperability vẫn chờ phần cứng.

### Nguyên tắc phụ thuộc

Renderer không sở hữu BLE, NVS, LittleFS hay vòng đời driver. Display adapter sở hữu giao tiếp panel/SPI/DMA. Các module nên giao tiếp qua API hẹp, dữ liệu có giới hạn và ownership/lifetime được ghi rõ.

**CHƯƠNG 06**

## Luồng khởi động và vận hành

### Hiện trạng startup

`app_main()` khởi tạo Arduino, chạy SHA-256 known-answer test và heap checkpoints, mở NVS mà không tự erase, mount LittleFS mà không tự format, chọn custom A/B face hợp lệ hoặc fallback, khởi tạo GC9A01 và render qua tile pipeline. RuntimeCoordinator quản lý degraded/running state. Nếu display sẵn sàng, firmware chạy vòng lấy mẫu GPIO9; giữ BOOT 900 ms để mở/đóng Connectivity, nhấn ngắn để bật/tắt BLE. BLE không tự khởi động khi boot. `display=ready` chỉ xác nhận panel init + SPI transfers trả success, không chứng minh hình ảnh nhìn thấy trên panel.

### Luồng runtime hiện có và giới hạn

1. Khởi tạo nền tảng và kiểm tra cấu hình board.
2. Khởi tạo storage an toàn, không tự động format hoặc erase khi lỗi.
3. Đọc metadata và xác định face slot hợp lệ; nếu không có face hợp lệ thì dùng fallback độc lập.
4. Khởi tạo display và render face hiện hành.
5. Khởi tạo các dịch vụ cần thiết theo chính sách năng lượng; BLE mặc định OFF.
6. Khi người dùng chủ động bắt đầu transfer, bật BLE cho session, nhận và xác minh gói, publish vào inactive slot rồi áp dụng có kiểm soát.
7. Khi session kết thúc, tắt BLE; runtime cập nhật dynamic state và quản lý sleep.

**Ranh giới kiểm chứng:** luồng source từ boot selection đến R1 render và WFS transfer/apply đã được nối. Panel hiển thị, GPIO9 electrical behavior, LittleFS/NVS persistence, BLE advertising/MTU và truyền gói qua trình duyệt vẫn cần kiểm thử trên board. Backlight, sleep và power policy chưa triển khai.

**CHƯƠNG 07**

## Watch Face Studio và WFS1

Watch Face Studio lưu thiết kế dưới dạng declarative model. WFS1 là container/transport package candidate, không phải một renderer và không tự đảm bảo visual parity.

### WFS1 package shape

```
WFS1 package
├── 64-byte binary header
├── JSON manifest
├── JSON layout
└── binary assets (for example RGB565 image payloads)
```

Header/section integrity, payload hash, manifest, asset metadata và layout semantics được kiểm tra qua các lớp validator. Firmware sử dụng bounded buffers và streaming source thay vì yêu cầu giữ toàn bộ gói lớn trong RAM.

### Đã có trong source (theo audit)

- WFS1 envelope/package reader và CRC32.

- Bounded JSON syntax validator, manifest/assets validator và layout validator.

- Package Verify orchestrator và mbedTLS SHA-256 adapter.

- Streaming PackageSource và POSIX/VFS descriptor adapter.

- POSIX/VFS staging writer với kiểm tra offset/length, fsync/fstat finalization.

- Exporter-generated golden packages cho text-only, one-image và multi-image layouts.

### Chưa được suy diễn là hoàn chỉnh

- Hardware validation for BLE Stop-and-Wait, negotiated MTU, notifications and complete phone-to-watch transfer.

- Physical LittleFS/NVS persistence, power-cut recovery and repeated boot tests.

- Dynamic values/timekeeping, scene updates, image assets and features outside R1.

- Full Web Device Preview pixel parity beyond the R1 subset.

- Backlight, sleep and battery/power management.

[WFS v1 audit](phase0/WFS_V1_AUDIT.md) · [Parser decision](phase0/WFS_JSON_PARSER_DECISION.md) · [Storage design](phase0/STORAGE_DESIGN.md)

**CHƯƠNG 08**

## Rendering parity: Web and ESP32

**Yêu cầu sản phẩm cốt lõi:** những gì được thiết kế và nhìn thấy trong Device Preview phải được tái tạo trên màn hình ESP32-C3 giống hệt nhất có thể trong phạm vi tính năng được hỗ trợ. Chỉ giống bố cục hoặc gần đúng là chưa đủ.

### Parity contract

Contract bao gồm tọa độ và rounding, clipping, z-order, transform/anchor/rotation/opacity, geometry/stroke, glyph metrics/baseline/spacing, image crop/scale/sampling, RGB565 conversion/byte order, alpha compositing, background restoration, dynamic values và không để stale pixels sau cập nhật.

Mục tiêu đo được là cùng một deterministic scene tạo ra framebuffer RGB565 240×240 giống byte-for-byte trên Web và native renderer cho tập tính năng exact-match. Khác biệt do panel vật lý phải tách khỏi khác biệt framebuffer.

### Audit hiện tại

- Web preview dùng DOM/CSS, SVG cho analog/shape, Canvas 2D cho wave và browser font/layout cho text.

- Firmware có WFS parsing/validation, storage primitives, WFS layout-to-scene adapter và R1 raster core gồm tile fill, RGB565, rectangle/circle, text layout, bundled WFS Mono font và z-ordered scene composer. R1 chỉ hỗ trợ một tập primitive giới hạn; Design Runtime hoàn chỉnh, GC9A01 path và Web Device Preview integration vẫn chưa có.

- Do đó parity hiện chỉ được chứng minh cho các golden scene R1 giới hạn trên host/native/WASM; parity của toàn bộ Template Studio và output trên panel thật vẫn NOT IMPLEMENTED.

### Hướng nghiên cứu

Ưu tiên prototype rasterization core C/C++ do dự án sở hữu, build WebAssembly cho Web preview và native C++ cho firmware/host test. Đây là candidate cần đo WASM bundle, build complexity, Flash/RAM/stack/CPU trên ESP32-C3. Nếu không phù hợp, hai renderer riêng phải tuân theo cùng Rendering Specification và cùng golden-image suite. Không nhúng JavaScript engine chỉ để đạt pixel parity.

### Roadmap

1. R0 — source audit: SOURCE-INSPECTED.
2. R1 — semantics, bounded C++ tile primitives, multiline text layout, stable scene composition, bundled/hash-pinned WFS Mono font và WFS layout-to-scene adapter đã có. Optional R1 workspace giữ nguyên RAM cost của generic package verification. Strict host + ASan/UBSan và ESP-IDF build PASS; WFS JSON fixture qua validator + adapter cho RGB565 golden byte-identical với native scene. Web editor/exporter feature enforcement và full Device Preview integration còn pending. Web Studio text preview now draws WFS Mono from the same generated bitmap glyph asset for compatible R1 text styles: IN PROGRESS.
3. R2 — native + WASM prototype đã có Emscripten build/test workflow; đang kiểm tra byte-identical RGB565 golden output và đo bundle/build trade-offs: IN PROGRESS.
4. R3 — quyết định shared core/fallback dựa trên số đo; mở rộng ảnh, alpha, rotation, arcs và effects theo từng feature gate: NOT STARTED.
5. R4 — Web preview migration sau khi R2/R3 chứng minh hướng đi phù hợp: NOT STARTED.
6. R5 — firmware Design Runtime, renderer, GC9A01: IN PROGRESS (static boot-time R1 package-to-scene path exists; dynamic updates and assets pending).
7. R6 — dynamic behavior, hardware and performance validation: NOT STARTED.

[Rendering specification and work plan](handbook/RENDERING.md) · [Display benchmark plan](phase0/DISPLAY_BENCHMARK.md)

**CHƯƠNG 09**

## Lưu trữ và phục hồi

### Phân chia dữ liệu

- **LittleFS:** partition `littlefs` được cấu hình trong custom 4 MiB partition table để lưu package/face files; mount adapter có policy không auto-format. Physical mount/read/write và provisioning chưa được xác minh.

- **NVS:** lưu metadata nhỏ, dùng namespace `watch_face` và hai key độc lập cho hai bản metadata.

- **Staging:** nhận package vào file tạm, finalize/fsync rồi verify trước khi publish.

### Đã có trong source

- LittleFS volume adapter và host tests cho ownership/idempotency/error handling.

- Active-face metadata codec (record 308 byte), generation comparison và two-copy store state machine; metadata candidate API trả hai bản ghi hợp lệ theo thứ tự generation mới nhất trước.

- ESP-IDF NVS backend và metadata session lifecycle; app startup hiện load metadata read-only, không ghi default và không tự erase NVS. Session đã expose API đọc các candidate cho recovery.

- Read-only boot selection coordinator đã hỗ trợ thử generation cũ nếu face mới nhất bị thiếu hoặc không hợp lệ; có host tests cho rollback policy.

- POSIX/VFS source và staging writer primitives.

### Còn thiếu / chưa xác minh

- Physical LittleFS mount/read/write và flash persistence.

- Full slot manager/commit/apply lifecycle.

- Stale .part cleanup đã được triển khai và gọi sau khi filesystem mount thành công; persistence vật lý và hành vi khi mất nguồn vẫn chưa xác minh.

- Power-cut recovery trên board và flash wear/timing.

- Custom partition table source đã xác định: NVS/PHY/factory offsets cũ được giữ nguyên; factory app 1 MiB; LittleFS chiếm phần còn lại của 4 MiB flash. CI build pass, nhưng phải xác nhận resolved local sdkconfig/partition table trước flash và chưa có target mount/persistence test.

### Chính sách khi LittleFS mount thất bại

Mục tiêu runtime là không reboot loop và tuyệt đối không tự format/erase. Coordinator phải chuyển sang degraded mode: giữ nguyên dữ liệu, không truy cập custom-face slots, tắt chức năng nhận/cập nhật face và dùng built-in fallback face nằm độc lập với LittleFS. Chỉ phục hồi storage qua quy trình chủ động, có kiểm tra.

**Ranh giới hiện tại:** LittleFS adapter có `format_if_mount_failed=false` và `grow_on_mount=false`. app_main tạo concrete LittleFS boot backend khi Kconfig partition label/mount path hợp lệ, thực hiện read-only NVS + boot face selection và cleanup stale `.part` sau mount thành công. Runtime Coordinator được nối vào app_main để báo storage/display readiness; host tests xác minh degraded-state policy. GC9A01 adapter đã khởi tạo ở startup và gửi diagnostic scene; đường boot-time load/verify/adapt/render cho custom WFS R1 face đã được nối vào `app_main()`. Phần dynamic runtime, sleep/backlight policy và hardware visual proof còn pending.

[Storage design](phase0/STORAGE_DESIGN.md) · [Security design](security/SECURITY_DESIGN.md)

**CHƯƠNG 10**

## Kết nối và truyền dữ liệu

BLE là transport dự kiến cho WFS transfer, nhưng chưa được tích hợp end-to-end. Runtime Coordinator đã có policy gate: BLE chỉ được xem là bật trong state `TRANSFERRING`, sau khi adapter báo session start thành công; khi boot, khi transfer chưa bắt đầu hoặc sau khi kết thúc session, BLE phải OFF. Hiện chưa có BLE adapter/controller runtime.

### Protocol direction

- Stop-and-Wait để giới hạn dữ liệu đang chờ và đơn giản hóa flow control.

- Chunk payload giới hạn theo ATT MTU và protocol overhead; mức tối đa dự kiến 216 byte khi MTU đủ lớn.

- ACK chỉ sau khi chunk được chấp nhận và ghi đầy đủ vào VFS writer; ACK hiện không phải cam kết fsync từng chunk.

- Duplicate cùng sequence và cùng bytes không được ghi lặp; sequence reuse với payload khác phải báo lỗi; out-of-order yêu cầu sequence mong đợi.

- Retry exhaustion kết thúc session, staging bị bỏ và active face phải được giữ nguyên.

Các quy tắc trên là protocol contract/planning; chưa chứng minh BLE runtime, điện thoại/browser interoperability hoặc target timing.

**CHƯƠNG 11**

## Tài nguyên, hiệu năng và năng lượng

- ESP32-C3 không có PSRAM theo cấu hình mục tiêu; mọi buffer cần bounded và có ngân sách.

- Ngân sách scratch tối đa của WFS streaming được tính tại compile-time là 28.480 bytes theo ABI ESP32-C3 (32-bit pointer): manifest 8.192 + layout 16.384 + I/O 512 + asset/object records 3.392 bytes. Đây là tổng dung lượng mảng caller-owned tính từ sizeof và được khóa bằng static_assert, **không phải số RAM đã đo khi chạy**. Không gồm backing package/source, descriptor, view descriptor hoặc task stack.
- GC9A01 driver giữ 2 KiB render tile + 2 KiB DMA wire buffer (4 KiB static object workspace), thay vì framebuffer 115.200 byte; DMA completion callback ngăn tái sử dụng buffer trước khi SPI hoàn tất.
- Active WFS scene path bổ sung tối đa 8 KiB static projection records, ngoài verifier workspace 28.480 byte. CI build run `46376316564` ghi nhận `libmain.a` đóng góp 39.309 byte DRAM (35.136 `.data` + 4.173 `.bss`); app binary `0x5FFE0` byte, còn `0xA0020` byte trong factory partition 1 MiB. Đây là số build CI, chưa phải heap/runtime measurement trên board.

- Ưu tiên tile/scanline rendering, không dùng full framebuffer 240×240 mặc định nếu chưa có benchmark chứng minh phù hợp.

- DMA buffer ownership phải rõ: FREE → COMPOSING → IN_FLIGHT → FREE; chỉ hoàn tất giao dịch mới cho phép tái sử dụng buffer.

- Đo render-only, SPI-only và combined; theo dõi median/P95/max, free heap, largest block, minimum heap, stack high-water và DMA heap.

- BLE OFF ngoài transfer session; sleep policy chỉ chốt sau khi có runtime và đo phần cứng.

[Display benchmark](phase0/DISPLAY_BENCHMARK.md) · [Runtime Coordinator](phase0/RUNTIME_COORDINATOR.md) · [Hardware test session](phase0/HARDWARE_TEST_SESSION_2026-11-30.md) · [Phase 0 measurements and gates](phase0/PHASE0_STATUS.md)

**CHƯƠNG 12**

## Kiểm thử và bằng chứng

### Trạng thái kiểm tra mới nhất

- GC9A01 RGB565 wire serializer: host test + ASan/UBSan PASS.
- WFS layout-to-R1 adapter, boot-selection digest propagation and existing storage/rendering suites: host regression + ASan/UBSan PASS (run `46376353738`).
- Partition-table firmware build: ESP-IDF 5.3.2 CI PASS cho cấu hình đã chạy.
- GC9A01 adapter + app_main active WFS scene-loader integration: default and configured-LittleFS ESP-IDF 5.3.2 builds PASS (run `46376316564`). Host regression run `46376353738` PASS; chưa có hardware visual test.
- LittleFS mount/provisioning, panel orientation/color/inversion và power policy: BLOCKED/NOT TESTED trên board.

### Phân loại bằng chứng

| Loại | Chứng minh được | Không chứng minh được |
| --- | --- | --- |
| Source inspection | Logic, API, giới hạn và cấu trúc được thấy trong code | Code chạy đúng trên target |
| Host tests | Behavior trong môi trường host; có thể kèm sanitizer | ESP-IDF integration hoặc peripheral behavior |
| ESP-IDF CI build | Compile/link với toolchain và dependency đã pin | Boot, GPIO, SPI, flash persistence, timing |
| Hardware test | Behavior thực tế trên board được thử | Không tự động chứng minh mọi board/revision hoặc mọi điều kiện |

### Quy tắc báo cáo

- Dùng PASS / FAIL / INCOMPLETE / BLOCKED theo từng gate.

- Ghi commit SHA, workflow run, test suite và phạm vi test.

- Không dùng “tested on hardware” nếu không có board run/log/evidence.

- Không kết luận “zero defects”; nêu phạm vi đã kiểm tra và phần còn rủi ro.

CI status và kết quả phải được đọc từ run tương ứng; nội dung handbook không thay thế workflow logs.

**CHƯƠNG 13**

## Quy trình phát triển và bảo trì

1. Xác định mục tiêu nhỏ, file/module bị ảnh hưởng và điều kiện chấp nhận.
2. Đọc source, API callers, build registration, schema/protocol và test liên quan trước khi sửa.
3. Thực hiện thay đổi có phạm vi giới hạn; giữ ownership, lifetime, bounds và error handling rõ ràng.
4. Chạy test gần nhất trước, sau đó chạy regression suites và ESP-IDF build phù hợp.
5. Đọc lại diff, tìm stale references, duplicate logic, unreachable paths và mismatch giữa docs/schema/code.
6. Cập nhật handbook/chuyên đề nếu thay đổi kiến trúc, API, trạng thái hoặc quyết định.
7. Báo cáo kết quả với commit/run evidence và các hạng mục BLOCKED.

### Quy tắc tài liệu

- Handbook là điểm vào và bản đồ tổng thể; tài liệu chuyên đề giữ thông tin chi tiết có tính chuẩn tắc.

- `README.md` ở root giữ ngắn, giới thiệu và trỏ đến handbook.

- Không sao chép nguyên văn nội dung dài giữa handoff và handbook; handoff là snapshot bàn giao, handbook là tài liệu điều hướng/giải thích.

- Khi có thay đổi, cập nhật trạng thái và liên kết; không để hai nguồn có cùng vai trò nhưng khác nội dung.

**CHƯƠNG 14**

## Quyết định kỹ thuật và lịch sử

| Chủ đề | Quyết định hiện tại | Trạng thái |
| --- | --- | --- |
| Firmware framework | ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 managed component, app_main sở hữu startup. | Baseline Phase 0 |
| Storage | LittleFS cho file package; NVS cho metadata nhỏ; không auto-format/erase khi lỗi. | Source foundation; hardware pending |
| WFS1 | Binary envelope + JSON manifest/layout + binary assets; bounded streaming verification. | Validation implemented; transfer/apply pending |
| Rendering | Giữ parity pixel-level là mục tiêu sản phẩm; R1/R2 chỉ prototype solid background, bitmap text, filled rectangle/circle và RGB565. Shared C/C++ core WASM/native vẫn là candidate, không phải quyết định đóng băng. | Narrow prototype; not frozen |
| Embedded JS engine | Không chọn làm giải pháp chính cho pixel parity. | RENDER-001 deferred |
| Fonts | Prototype dùng bitmap font được bundle và có metrics xác định; pipeline font mở rộng để sau. | Initial subset only |
| Security | Baseline nhẹ cho thiết bị cá nhân; không thêm encryption/key management nặng khi chưa có nhu cầu cụ thể. | Policy |
| BLE pairing/bonding | Chưa quyết định; đánh giá khi chọn stack dựa trên chi phí thực tế và mức phơi nhiễm trong transfer window ngắn. | Deferred to BLE integration |

[Security policy](security/SECURITY_DESIGN.md) · [Long-term vision index](../long_term_vision/README.md)

**CHƯƠNG 15**

## Hướng dẫn Gemini, Meta và reviewer

Reviewer nên đánh giá repository ở branch được chỉ rõ, không chỉ dựa trên tài liệu. Nếu môi trường review không truy cập/clone được repository, phải nói rõ review chỉ dựa trên handbook và source được paste/đính kèm; không được tuyên bố đã kiểm tra branch hoặc source mới nhất. Reviewer cần liệt kê chính xác file còn thiếu để xác minh các nhận xét. Ưu tiên phát hiện sai lệch giữa mô tả và code, rủi ro tích lũy, complexity không cần thiết và thiếu test.

### Phạm vi review đề nghị

1. Đối chiếu kiến trúc trong handbook với source tree, dependency graph và CMake registration.
2. Rà soát ownership/lifetime của non-owning views, caller-owned workspaces, file descriptor và storage session.
3. Kiểm tra bounds, integer overflow, error propagation, retry behavior và failure recovery.
4. Đánh giá RAM/stack/Flash/CPU của WFS validators và storage path; phân biệt host estimates với target measurements.
5. Kiểm tra schema ↔ frontend exporter ↔ firmware validator consistency.
6. Đánh giá roadmap rendering parity: feature matrix, shared core feasibility, font/image pipeline và golden tests.
7. Chỉ ra module/file có thể đơn giản hóa hoặc gộp; tránh đề xuất abstraction chung chung.
8. Đề xuất test cụ thể và thứ tự triển khai theo mức độ rủi ro/giá trị.

[Mở AI Review Brief](handbook/AI_REVIEW_BRIEF.md) — checklist và định dạng báo cáo dành cho Gemini, Meta hoặc reviewer độc lập.

### Định dạng phản hồi mong muốn

- **Critical:** lỗi có thể gây mất dữ liệu, crash, sai hiển thị nghiêm trọng hoặc chặn build.

- **High:** thiết kế/logic có rủi ro lớn hoặc thiếu kiểm chứng quan trọng.

- **Medium:** maintainability, performance hoặc coverage có thể cải thiện.

- **Low:** cleanup, naming, documentation và tối ưu nhỏ.

Với mỗi finding, yêu cầu reviewer ghi file/symbol/đường dẫn code, tình huống tái hiện, tác động, bằng chứng và đề xuất sửa tối thiểu. Không chấp nhận nhận xét kiểu “nên tối ưu memory” nếu không chỉ ra allocation/buffer/stack cụ thể.

**CHƯƠNG 16**

## Thuật ngữ

**WFS1** — Container format cho watch-face package; gồm header nhị phân, manifest/layout JSON và binary assets.

**RGB565** — Pixel format 16-bit dùng cho màn hình; 5 bit đỏ, 6 bit xanh lá, 5 bit xanh dương.

**Framebuffer** — Vùng dữ liệu pixel hoàn chỉnh hoặc vùng pixel được render để gửi ra display.

**Golden image** — Output tham chiếu xác định từ scene/state cố định, dùng để so sánh pixel và hash.

**WASM** — WebAssembly; target biên dịch có thể chạy trong browser sandbox.

**DMA** — Direct Memory Access; cơ chế truyền dữ liệu phần cứng mà không cần CPU copy từng byte.

**LittleFS** — Filesystem dành cho embedded flash.

**NVS** — Non-Volatile Storage của ESP-IDF, phù hợp metadata/key-value nhỏ.

**Non-owning view** — Struct giữ con trỏ/span đến dữ liệu do caller sở hữu; dữ liệu gốc phải còn sống và không bị sửa trong thời gian view được dùng.

**Stop-and-Wait** — Protocol chỉ cho phép một chunk đang chờ ACK tại một thời điểm.

Project Technical Handbook · ESP32-C3 Smart Watch

Đây là bản đồ kỹ thuật sống; đối chiếu source, test logs và trạng thái branch trước khi thực hiện thay đổi.
[↑ Về mục lục](#table-of-contents)

---

## Related engineering documents

- [Rendering Specification & Engineering Plan](handbook/RENDERING.md) — normative rendering parity contract, feature matrix, candidate shared raster core, resource constraints and R0–R6 gates.
- [AI Review Brief](handbook/AI_REVIEW_BRIEF.md) — mandatory review scope, evidence rules and response format.
- [Project Handoff Report](PROJECT_HANDOFF_REPORT.md) — concise current implementation/status snapshot.
- [Archived Handoff History](archive/PROJECT_HANDOFF_HISTORY_2026-11-29.md) — chronological historical notes; not authoritative for current status.
- [Phase 0 Status](phase0/PHASE0_STATUS.md) — current phase gates and CI evidence.
- [GC9A01 Display Driver Design](phase0/DISPLAY_DRIVER_DESIGN.md) — SPI/DMA adapter, tile memory budget, diagnostic boot integration and hardware test gates.\n- [WFS v1 BLE Protocol](phase0/WFS_BLE_PROTOCOL.md) — current Web GATT UUIDs, frame format, message IDs, ACK/retry contract and VERIFY/APPLY boundary.
- [WFS v1 Audit](phase0/WFS_V1_AUDIT.md) — frontend protocol and package contract audit.
