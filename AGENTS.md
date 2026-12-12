# Hướng dẫn dự án — Viet Keyboard by TD

## Bắt đầu một chat tiếp nối

1. Đọc `STATUS.md` để biết việc đã làm, bằng chứng kiểm thử và phần còn thiếu.
2. Đọc `README.md` để chạy, build và kiểm thử. Mọi lệnh ở đó chạy từ thư mục repo này.
3. Khi cần bối cảnh, đọc `docs/PRODUCT_REQUIREMENTS.md`, `docs/PLAN.md` và
   `docs/CONVERSATION_CONTEXT.md`. Tra nguồn tại `docs/SOURCE_REVIEW.md` và
   giới hạn Windows tại `docs/WINDOWS_INTEGRATION.md`.
4. Kiểm tra trạng thái Git và các thay đổi hiện có trước khi sửa. Tiếp tục trên
   repo đang có; giữ công việc của người dùng và các chat trước.

`AGENTS.md` lưu cách làm việc lâu dài; `STATUS.md` lưu tiến độ thay đổi theo
phiên; `README.md` lưu cách sử dụng. Cập nhật đúng tệp khi công việc thay đổi.

## Mục tiêu và ưu tiên sản phẩm

- Bộ gõ tiếng Việt cho Windows, dùng engine UniKey thật, Telex/VNI và
  autocorrect hướng đến trải nghiệm Gboard.
- MVP chạy hoàn toàn local, không AI, không API key và không cần Python để
  dùng bộ gõ Windows native. Demo Python phục vụ phát triển correction.
- Ưu tiên gõ đúng, độ trễ thấp và giảm sửa nhầm tên riêng, English, ticker,
  code, email/URL. Các ví dụ bắt buộc: `ngừoi → người`, `đươc → được`, `tôii → tôi`.
- Tự sửa chỉ khi có bằng chứng đủ chắc; trường hợp mơ hồ đưa gợi ý và giữ
  quyền quyết định của người dùng. Không coi thiếu từ trong dictionary là lỗi.
- Giữ công tắc English/autocorrect, hoàn tác và ngoại lệ. Autostart mặc định
  tắt; chỉ bật theo lựa chọn của người dùng.
- Phạm vi đã được mở rộng từ demo sang bộ gõ Windows theo yêu cầu người dùng.
  Những đề xuất nâng cấp gần Gboard trong STATUS chưa phải tính năng đã hoàn tất.

## Kiến trúc cần giữ rõ

| Thành phần | Vai trò |
|---|---|
| `third_party/unikey/` | Snapshot 19 tệp upstream, engine/charset |
| `native/bridge.cpp` | C ABI/DLL gọi engine từ Python |
| `native/windows_core.hpp` | Composition, rule một từ/ngữ cảnh trái và Unicode delta native |
| `native/text_metrics.hpp` | Hàm thuần: NFC, khung không dấu, khoảng cách OSA, bằng chứng Telex |
| `native/candidate_index.hpp` | Chỉ mục ứng viên symmetric-delete, `inferNovelTarget`, gợi ý top-k; xem `docs/CANDIDATE_ENGINE.md` |
| `native/candidate_tool.cpp` | Oracle tuyến tính, `--verify`/`--bench`; chạy qua `scripts/test_candidates.py` |
| `native/windows_host.cpp` | Điểm ghép của host: dựng LaunchContext, chạy lệnh CLI hoặc host thường trú |
| `native/host/` | Module của host trong cùng một translation unit: hook, SendInput, worker UIA, tray/hotkey, cửa sổ, CLI, harness, self-test. Sơ đồ lớp và quy tắc ở `native/host/README.md` |
| `native/personal_store.hpp` | Codec UTF-8, lock/ghi nguyên tử, worker lưu lựa chọn cá nhân, kiểm toán và gộp store |
| `native/diagnostics.hpp` | Nhật ký hoạt động chỉ có metadata, bộ đếm của hook và bản ghi crash |
| `native/tsf_service.cpp` | TSF preview: profile, key sink, composition và edit session |
| `native/input_policy.hpp` | Chính sách metadata cho ô chuẩn, composer Zalo và editor Notepad++/Scintilla đã nhận diện |
| `native/generated_data.hpp` | Bảng sinh từ dữ liệu; không chỉnh bằng tay |
| `viet_keyboard/` | Wrapper engine, correction/edit distance, session, CLI và demo Tk |
| `data/` | Dictionary, rule, danh sách English và cấu trúc âm tiết (`phonotactics.json`) |
| `tests/` | Python regression và fixture Telex upstream |
| `scripts/` | Sinh dữ liệu native, build, kiểm thử toàn vẹn, benchmark và đóng gói |
| `installer/` | Script Inno Setup cho trình cài theo người dùng; build qua `scripts/build_installer.py` |

Đổi dữ liệu JSON thì build lại host và TSF để sinh bảng native tương ứng.
Host hook tự sửa rule một từ và rule ngữ cảnh trái đã khai báo, giữ tối đa
3 từ hợp lệ do chính host nhập trong RAM. Không đọc surrounding text, không
log, reset khi focus/cursor/mode/edit thay đổi. TSF preview tắt ngữ cảnh mới.
Candidate ranking/edit distance nằm ở Python; không báo rằng popup, mô hình
ngữ nghĩa hoặc dự đoán từ tiếp theo đã có. Xem `docs/CONTEXT_CORRECTION.md`.
Host hook và Python có từ điển cá nhân `%LOCALAPPDATA%\VietKeyboard\personal.tsv`: khi
học bật, tự lưu cặp sửa đã thực sự áp dụng và ngoại lệ khi hoàn tác; vẫn
cho phép lựa chọn tường minh. TSF chưa nạp store. Xem `docs/PERSONAL_DICTIONARY.md`.
Khi học bật, corrector được suy luận lỗi mới từ bảng ứng viên sinh từ dictionary
và Telex chuẩn, nhưng chỉ áp dụng ứng viên duy nhất có bằng chứng mạnh; TSF tắt
suy luận này vì chưa nạp công tắc/store cá nhân.
Token đúng cấu trúc âm tiết tiếng Việt (`viet_keyboard/syllable.py`, `SyllableRules`)
không bao giờ bị suy luận sửa: `cô`/`có`, `cửa`/`của`, `mời`/`mới` khác nhau về
nghĩa, chỉ ngữ cảnh mới phân biệt được. Ngoại lệ có chủ đích duy nhất là rule
`sưa → sửa` theo ví dụ người dùng yêu cầu. Từ điển 133 từ không đủ để coi từ
ngoài danh sách là lỗi, nên đừng nới điều kiện này để tăng số lần tự sửa.
Host/Python còn có hàng chờ duyệt thủ công: chỉ token nghi ngờ có gợi ý local
(sai cấu trúc âm tiết, hoặc từ thường gặp bị thiếu dấu như `khong`),
một gợi ý và tối đa 3 token ngữ cảnh trái tự gõ; không giới hạn riêng số hàng,
chỉ ngừng thêm khi file gần chạm giới hạn dung lượng để lựa chọn thật vẫn lưu được. Không lưu
văn bản bên phải/toàn câu/app/thời điểm/clipboard. Phê duyệt mới tạo rule.
Cặp review bị người dùng loại được lưu bền theo `source → suggestion`, chặn
đúng gợi ý đó cho tới khi người dùng chọn cho phép gợi ý lại.

## Quy tắc kỹ thuật và dữ liệu

- Không làm việc mạng, đọc đĩa, chờ IPC/COM hoặc chạy mô hình trong callback
  keyboard hook. UI Automation hiện chạy trên worker riêng; kết quả không rõ
  hoặc quá cũ phải cho phím đi qua nguyên trạng.
- Notepad++ chỉ nhận đúng HWND Scintilla có UIA metadata an toàn. Các GET
  readonly/selection/mode bằng SendMessageTimeout chỉ ở worker. Giữ ngoại lệ
  focus autocomplete giới hạn ListBox/ListBoxX cùng thread/frame với editor;
  readonly/OVR/nhiều con trỏ/vùng chọn cột vẫn pass-through.
- Không ghi log phím/văn bản, không đọc clipboard hoặc giá trị văn bản của
  ứng dụng khác để thu thập dữ liệu. Tính năng ngữ cảnh tương lai cần xác định
  phạm vi đọc và cách giữ dữ liệu local rõ ràng trước khi triển khai.
- Nhật ký hoạt động (`%LOCALAPPDATA%\VietKeyboard\logs`) chỉ nhận metadata: vòng đời,
  lỗi với thông điệp cố định, bộ đếm cộng dồn. Không bao giờ truyền chữ đã gõ, token,
  từ cá nhân, tiêu đề cửa sổ hay giá trị ô nhập vào `activityLog.write`; tên process
  chỉ ghi khi người dùng bật `log_detail=1`. Hook chỉ tăng bộ đếm hoặc PostMessage,
  không gọi log trong callback. `scripts/test_activity_log.py` và
  `scripts/test_integration.py` kiểm tra quy tắc này. Không ghi minidump vì bộ nhớ
  có thể chứa từ đang gõ.
- Khi học bật, chỉ lưu cặp token trước/sau một autocorrect đã thực sự
  áp dụng, token hoàn tác, lựa chọn tường minh hoặc hàng chờ giới hạn nêu trên. Không biến rule chỉ
  đúng nhờ ngữ cảnh thành cặp vô điều kiện. Không lưu lịch sử câu/phím,
  app hay thời điểm. Hook chỉ xếp mutation; lock/I/O/nạp file chạy trên worker.
- Giữ bảo vệ ô mật khẩu, readonly, process quyền cao hơn và ô chưa phân loại
  được. Không mở rộng thành xử lý mọi cửa sổ để che lỗi tương thích.
- Reset composition khi đổi focus, con trỏ/vùng chọn, mode hoặc shortcut.
  Tách phím phát sinh bởi host để tránh vòng lặp; xử lý Unicode theo ký tự,
  không dùng số byte UTF-8 để xóa chữ.
- Không sửa source vendored nếu không cần. Nếu cập nhật/sửa upstream, ghi
  provenance, thay đổi và manifest hash tương ứng; giữ copyright/notices.
- Repo mới dùng GPL-2.0-or-later; source upstream có GPL/LGPL theo từng tệp.
  Giữ `LICENSE`, `LICENSES/`, `THIRD_PARTY_NOTICES.md`. Gói phân phối phải kèm
  source và script build tương ứng. Kiểm tra giấy phép dữ liệu mới trước khi dùng.

## Build và xác minh

- Repo nằm ở `D:\Projects\Viet_Keyboard_by_TD` (trước 11/12/2026 tên là "Bàn phím VietGPT", ở
  `D:\Documents\Codex\...\outputs`). Zig, cache build và file trung gian nằm trong `.work\` (Git bỏ qua).
  Các mục cũ trong `STATUS.md` giữ tên cũ (VietGPT.exe, `%LOCALAPPDATA%\VietGPT`...) vì là nhật ký.
- Build đã xác minh bằng Zig 0.13.0, Windows x64. CMake/MSVC và CI mới là
  scaffold, chưa có kết quả chạy; chỉ nâng trạng thái sau khi kiểm tra thật.
- Trước khi ghi đè exe đang chạy, dùng `VietKeyboard.exe --quit`; kiểm tra nó đã
  thoát rồi build. Với thay đổi DLL, đóng demo Python đang giữ DLL nếu cần.
  Muốn build thử khi host còn chạy, đặt `VG_HOST_OUTPUT`/`VG_TSF_OUTPUT` sang
  `build-next\` và trỏ `VIETKB_HOST`/`VIETKB_TSF` vào đó khi chạy script test.
- Trên máy này có thể có nhiều phiên làm việc cùng repo. Kiểm tra `ListAgents` và
  so sánh file trước khi sửa; đừng build/triển khai đè khi phiên khác đang dở việc.
- Kiểm thử đúng phần thay đổi. Với engine/correction/dữ liệu, chạy vendor
  verification, Python regression và native self-test theo README. Thay đổi
  host/focus/SendInput cần thêm harness foreground và ca trong ứng dụng liên quan.
- Harness Windows yêu cầu không có bộ gõ khác và cửa sổ thử giữ foreground.
  Chạy bằng `scripts/test_integration.py`: script từ chối báo đạt nếu thiếu dòng
  kết quả, và kiểm tra log không chứa chữ đã gõ.
  Đừng diễn giải xung đột UniKey hoặc mất focus thành engine đã vượt kiểm thử.
  Phiên trước UniKey elevated không thể bị đóng bằng công cụ; người dùng đã
  tự thoát. Kiểm tra trạng thái mới nếu gặp lại xung đột.
- Test học/undo phải dùng file fixture dưới `.cache` qua VIETKB_PERSONAL_FILE;
  harness thường không ghi state. Restart không xóa từ cá nhân đã lưu.
  Giữ lựa chọn thật của người dùng, khôi phục host dùng file mặc định khi
  nhiệm vụ bao gồm bàn giao bản đang chạy.
- Benchmark core sau warmup không thay thế latency khi gõ trong ứng dụng.
  Đo lại khi thay thuật toán/dữ liệu hoặc có nghi ngờ hiệu năng.
- Ghi ngày, lệnh, kết quả và phạm vi chưa xác minh vào STATUS/TEST_REPORT.
  Cập nhật hash build khi tạo binary mới đã kiểm tra. Đóng gói bằng
  `scripts/package.py`; loại state, Git, compiler/cache và dữ liệu cá nhân.

## Bàn giao cuối mỗi nhiệm vụ

Cập nhật `STATUS.md`: thay đổi đã thực hiện, kiểm thử thực tế, lỗi/giới hạn,
việc tiếp theo và trạng thái chạy/cài đặt với thời điểm xác minh. Cập nhật
README khi lệnh hoặc cách dùng đổi. Nếu có gói ZIP, tạo lại khi source/docs
thay đổi. Không đánh dấu tương đương Gboard hoặc tương thích mọi app chỉ dựa
vào số ca kiểm thử hữu hạn. Trao đổi với người dùng bằng tiếng Việt rõ ràng.
