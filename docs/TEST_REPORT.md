# Báo cáo xác minh MVP 0.2

Ngày 06/10/2026. Windows 11 x64, Python 3.12.14, Zig 0.13.0,
target `x86_64-windows-gnu`, tối ưu O2. DLL và host `VietKeyboard.exe` đã build thật;
exe dùng subsystem Windows, không mở cửa sổ terminal khi chạy nền.

## Kết quả chức năng

- 24 unittest pass, gồm test có 1.307 fixture Telex của upstream.
- 24 quy tắc reachable và idempotent; toàn bộ 129 từ hạt giống được giữ nguyên.
- Telex, VNI, các ví dụ bắt buộc, punctuation, Unicode NFD, Backspace/reset,
  nhiều session/thread, lifecycle đóng engine, ngoại lệ và undo hoạt động
  trong harness local.
- Mẫu tên/English/ticker/code/URL/emoji giữ nguyên ở lớp autocorrect. Mode
  English giữ nguyên phím; raw uppercase có số được giữ cả trong VNI.
- 19 tệp vendored đối chiếu SHA256 pass; nguyên byte so với snapshot upstream.
- CLI thật qua launcher Python đã chạy đúng câu và ba ví dụ sửa lỗi.
- 1.498 native checks pass, gồm 1.307 fixture Telex, VNI, toàn bộ rule/từ hợp
  lệ, NFC, bảo vệ token, Unicode delta, Backspace và chữ đầu viết hoa.
- Harness nhận phím Windows thật (SendInput qua hook), 8 ca pass: Telex,
  VNI, tự sửa `tôii`, hoàn tác, English/ticker, chế độ tắt, ES_PASSWORD và
  đổi focus. Harness chỉ gửi/đọc fixture trong Edit do chính ứng dụng tạo.
- Đã cài shortcut Start Menu cho người dùng hiện tại, xác minh trỏ tới đúng
  exe. Host đang bật: `running enabled telex autocorrect hook-ready`.
- Thử ngoài host trong textarea của trang HTML local trên Google Chrome:
  phím `tooi dduowcj ` cho `tôi được `; `tooii ` tự sửa thành `tôi `.
  Backspace khôi phục `tôii `. Bước này đi qua worker UI Automation để phân
  loại ô nhập của process khác. Đã đóng tab thử và khởi động lại host để
  xóa ngoại lệ trong phiên do kiểm thử hoàn tác tạo ra.
- Notepad++ được thử trong tab trống: metadata báo pane, nên host bỏ qua;
  phím `tooi ` giữ nguyên. Đã dọn chuỗi fixture trong tab này.

Upstream fixture chạy `spell_check=False, restore_non_vn=False`, đúng cấu hình
của test nguồn. Test MVP khác dùng `True/True`. Một test Backspace xóa ký tự
Unicode, không giả định xóa phím dấu để khôi phục chữ trước đó.

## Sửa tương thích Zalo — 06/10/2026

Ô soạn tin Zalo PC 26.9.10 được UIA báo `Group`, framework `Chrome`,
AutomationId `richInput`. Bản trước chỉ chấp nhận Edit/Document, nên bỏ qua
ô này dù ValuePattern cho phép nhập. Bổ sung policy nhận diện đúng composer
trong `Zalo.exe` và vẫn yêu cầu metadata password/focus/enabled/process,
IsReadOnly xác định và false. Group/Pane khác không được mở rộng xử lý.
Worker kiểm tra lại HWND focus trước khi công bố kết quả; hook vẫn không gọi
COM hay đọc nội dung ô nhập. Thêm CLI `--inspect-focus` chỉ in cờ metadata.

Các lệnh đã chạy từ repo:

```powershell
$env:VG_BUILD_CACHE = Join-Path (Get-Location) '.cache\zig'
.\scripts\python.cmd scripts/build_windows.py
.\scripts\python.cmd scripts/verify_vendor.py
.\scripts\python.cmd -m unittest discover -s tests -v
.\build\VietKeyboard.exe --self-test | Out-String
.\build\VietKeyboard.exe --integration-test | Out-String
.\build\VietKeyboard.exe --inspect-focus | Out-String
.\build\VietKeyboard.exe --status | Out-String
```

- Build Zig 0.13.0 x64 pass; DLL giữ nguyên. Hash exe mới ở `build.json`.
- Vendor: 19 tệp pass. Python: 24 tests pass, gồm 1.307 fixture upstream.
- Native: **1.521 checks pass**; thêm 23 checks cho policy editable/readonly,
  password, metadata lỗi, group không nhận diện và không có ValuePattern.
- Harness Windows: **8 ca pass** trên desktop thật. Lần đầu bị mất foreground
  vì ShowWindow đầu tiên tuân theo SW_HIDE của launcher. Đã sửa cửa sổ thử
  để hiển thị/restore khi được yêu cầu và chạy lại đạt đủ 8 ca.
- Metadata thực tế ở ô Zalo 26.9.10:
  `known=1 password=0 focused=1 enabled=1 same-process=1 standard-text=0
  group=1 zalo=1 chrome=1 rich-input=1 value-pattern=1 readonly-known=1
  readonly=0 permitted=1`.
- `--status` ngoài sandbox xác nhận `running enabled telex autocorrect
  hook-ready`. Lệnh trong desktop cô lập của sandbox trước đó báo
  `not-running`; không diễn giải thành host desktop người dùng đã thoát.

**Telex Zalo được người dùng xác nhận bằng gõ tay.** Người dùng nhập fixture
`tooi dduowcj ` và xác nhận kết quả `tôi được ` sau khi dừng công cụ giao diện.
Zalo đang chạy từ thư mục bản 26.10.10 tại lần xác minh cuối 09:46:13
06/10/2026 (Asia/Saigon). Đây là xác nhận của người dùng; không có assertion
tự động về giá trị ô nhập. Chưa kiểm tra VNI/correction/undo trực tiếp trong
Zalo; các ca đó pass trong harness riêng của Viet Keyboard by TD.

Trong phiên, Zalo đổi sang 26.10.10.3064 và cửa sổ biến mất khi đang dùng công cụ
giao diện. Windows Application Event 1000 ghi crash trong `Zalo.exe` lúc
09:41 và 09:43 (Asia/Saigon), mã `0x80000003`/`0xc000041d`. Chưa phân biệt
nguyên nhân từ UIA của host, công cụ giao diện hay bản Zalo. Đã ngừng công cụ
giao diện và chuyển sang nhờ người dùng tự gõ fixture với host đang bật.
Sau đó người dùng xác nhận Telex hoạt động; chưa kết luận nguyên nhân crash.
Không gửi tin nhắn; không lưu ảnh hoặc nội dung cuộc trò chuyện vào repo.

Lần bàn giao 09:46:13: host `running enabled telex autocorrect hook-ready`,
shortcut Start Menu tồn tại và target khớp exe trong repo, autostart tắt,
UniKey không chạy. Không thay benchmark core vì thuật toán/dữ liệu không đổi.

Đóng gói bằng `.\scripts\python.cmd scripts/package.py`, tạo lại
`../VietKeyboard-MVP.zip`. Kiểm tra CRC archive, đối chiếu đủ 74 tệp
source/docs/binary với repo và SHA256 exe/DLL với `build.json`: pass.
Không có state, Git, cache/compiler hay ảnh/nội dung trò chuyện trong gói.

## Sửa ô lời nhắn bảng Chia sẻ Zalo — 06/10/2026

Ô lời nhắn Chia sẻ vẫn là Group/Chrome/AutomationId `richInput`, nhưng
ValuePattern được UIA xác nhận không có. Chẩn đoán cũng không lấy được
TextPattern/TextEdit. LegacyIAccessible trả role 20 (Grouping), state
1048580 (Focused + Focusable); chưa có cờ ReadOnly/Protected/Unavailable/
Invisible/Offscreen. Bổ sung nhánh này chỉ cho đúng composer đã nhận diện.
Không dùng MSAA để vượt qua ValuePattern readonly hoặc lỗi IsReadOnly.
Chỉ đọc role/state; không gọi get_CurrentValue, get_CurrentName, GetText,
clipboard hoặc SetValue. Các lời gọi nằm trên worker; hook không chờ COM.

Các lệnh chạy từ repo, GUI/harness/diagnostic chạy trên desktop thật:

```powershell
.\build\VietKeyboard.exe --quit | Out-String
$env:VG_BUILD_CACHE = Join-Path (Get-Location) '.cache\zig'
.\scripts\python.cmd scripts/build_windows.py
.\build\VietKeyboard.exe --self-test | Out-String
.\build\VietKeyboard.exe --integration-test | Out-String
.\build\VietKeyboard.exe --inspect-focus | Out-String
.\build\VietKeyboard.exe --status | Out-String
.\scripts\python.cmd scripts/package.py
```

- Build Zig 0.13.0 x64 pass. Headers MinGW trong Zig thiếu constant
  UIA_IsReadOnlyAttributeId; dùng ID 40015 đã đối chiếu tài liệu Microsoft
  cho diagnostic TextPattern. Policy MSAA constants được static_assert
  với Oleacc.h trong build. Hash exe mới ở `build.json`, DLL giữ nguyên.
- Native: **1.543 checks pass**, thêm 22 ca từ baseline 1.521 cho MSAA,
  metadata thiếu, password/readonly, hidden/disabled, mất focus, role sai,
  ValuePattern có readonly/lỗi không bị fallback ghi đè.
- Harness foreground: **8 ca pass**, gồm password và đổi focus.
- Diagnostic thực tế ô Chia sẻ: `safe-window=1 stable=1 known=1 password=0
  focused=1 enabled=1 same-process=1 standard-text=0 group=1 zalo=1 chrome=1
  rich-input=1 automation-id=richInput value-pattern=0 readonly-known=0
  readonly=1 text-edit=0 text-pattern=0 value-unavailable-known=1
  legacy-known=1 legacy-role=20 legacy-state=1048580 permitted=1`.
  `readonly=1` ở đây là default khi ValuePattern không có; nhánh MSAA dùng
  state đã đọc được để quyết định. Không diễn giải riêng cờ này thành
  readonly của composer.
- Người dùng **gõ tay ngay trong ô lời nhắn của bảng Chia sẻ và xác nhận
  `tooi dduowcj ` → `tôi được `**. Không có assertion đọc nội dung control.
  Không bấm nút Chia sẻ, không gửi hay thay lời nhắn có sẵn bằng công cụ.
  Chưa thử VNI/correction/undo trực tiếp trong dialog; đã pass trong harness.
- Chỉ dùng list/activate của công cụ UI để giữ foreground; không đọc cây
  nội dung hay chụp cửa sổ Zalo trong phiên Chia sẻ. Ảnh do người dùng đính
  kèm được xem từ Temp, không sao chép vào repo hoặc ZIP.
- Lần cuối **10:01:12 ngày 06/10/2026 (Asia/Saigon)**: host
  `running enabled telex autocorrect hook-ready`, UniKey không chạy,
  autostart tắt. Shortcut giữ target như phiên 09:46:13.
- Không đổi engine/DLL/data; Python 24 tests/vendor 19 files là kết quả
  phiên trước, không tuyên bố chạy lại. Không đo lại core benchmark.
- ZIP tạo lại qua package.py, kiểm tra đủ 74 tệp khớp source/docs/binary,
  CRC và SHA256 exe/DLL khớp manifest; loại state/cache/Git/dữ liệu cá nhân.

Nguồn API: [LegacyIAccessible role/state](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-implementinglegacyiaccessible),
[MSAA state constants](https://learn.microsoft.com/en-us/windows/win32/winauto/object-state-constants),
[Text attribute identifiers](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-textattribute-ids).

## Rà soát kiến trúc — 06/10/2026

Đọc source và đối chiếu tài liệu Microsoft; kết luận/phát hiện chi tiết ở
[ARCHITECTURE_REVIEW](ARCHITECTURE_REVIEW.md). Không sửa host/engine/data.

Các lệnh chạy lại từ repo:

```powershell
.\scripts\python.cmd scripts/verify_vendor.py
.\scripts\python.cmd -m unittest discover -s tests -v
.\build\VietKeyboard.exe --self-test | Out-String
.\scripts\python.cmd -m viet_keyboard compose 'tooi dduowcj '
.\scripts\python.cmd -m viet_keyboard compose 'tooii '
Get-FileHash build/VietKeyboard.exe,build/viet_keyboard_engine.dll -Algorithm SHA256
# --status chạy ngoài desktop cô lập của sandbox:
.\build\VietKeyboard.exe --status | Out-String
```

- Vendor 19 tệp pass; Python 24 tests pass trong 0,048 s, gồm 1.307 fixture;
  native 1.543 checks pass. Hash hai binary khớp `docs/build.json`.
- Telex CLI `tooi dduowcj ` → `tôi được `. CLI `tooii ` → `tooii `;
  native trước đây `tôi `: ghi khác biệt boundary/restore, chưa sửa parity.
- Probe riêng include `native/input_policy.hpp` thật; tất cả cờ metadata
  known/focused/enabled/sameProcess/standardTextControl/textEditPattern true,
  password false, ValuePattern không có. Policy trả permitted=1 cho readonly
  unknown và true; ValuePattern readonly true trả 0. Xác nhận khoảng thiếu
  trong logic readonly của nhánh TextEdit, chưa tái hiện ở control app khác.
- Probe build/run bằng Zig 0.13.0, source/exe/cache trong
  `.cache/architecture-review`. Compiler có warning dllexport ở libunwind,
  exit 0; không build lại hay ghi đè exe/DLL đang dùng. Probe không đóng gói.
- Desktop thật **10:06:59 (Asia/Saigon)**: host `running enabled telex
  autocorrect hook-ready`, shortcut tồn tại/target đúng, autostart tắt,
  không thấy UniKey. Không thay cấu hình hoặc trạng thái host. Lệnh status
  trong sandbox báo not-running; đã đối chiếu desktop thật.
- Không chạy lại harness foreground hoặc ứng dụng Zalo/Chrome/Office trong
  phiên này. Baseline pass không chứng minh readonly TextEdit-only hoặc
  quản lý con trỏ/vùng chọn đầy đủ. Các phát hiện chỉ được ghi nhận, chưa sửa.
- Tạo lại ZIP bằng `scripts/package.py` sau cập nhật tài liệu; không đổi
  hash manifest binary, số đo benchmark hoặc kết quả tương thích trước đó.
  Kiểm tra CRC, đối chiếu đủ 75 tệp với source/docs/binary trong repo và
  SHA256 exe/DLL với manifest: pass. State, Git và probe/cache không vào gói.

## Nâng cấp TSF 0.3-preview — 06/10/2026

Thay đổi được kiểm tra:

- `native/tsf_service.cpp`: COM activation/profile, `ITfKeyEventSink`,
  `ITfEditSession`, `ITfContextComposition`, selection và undo correction.
- `native/input_policy.hpp` và collector UIA: TextEdit-only cần thuộc tính
  readonly biết rõ và bằng false.

Kết quả thực chạy sau build Zig 0.13.0 x64:

```text
verify_vendor.py: 19 files passed
unittest: 24 tests passed
VietKeyboard.exe --self-test: 1545 checks passed
test_tsf.py: 8 checks passed
```

`test_tsf.py` tải DLL trực tiếp, kiểm tra exports/COM factory và core mà không
đăng ký profile. Registration roundtrip không nâng quyền trả `0x80004005`;
HKCU/HKLM/profile được kiểm tra không còn mục của Viet Keyboard by TD sau lần thử. Script
registration hiện yêu cầu Administrator, launcher dùng UAC. Chưa chạy lại ca
này có UAC và chưa bật profile để gõ thật.

Foreground integration harness được chạy lại hai lần nhưng cửa sổ test mất
focus nên harness dừng. Đây là lỗi điều kiện kiểm thử, không được tính pass hay
fail logic. Bằng chứng 8 cases pass trong phần trước vẫn thuộc binary phiên
trước; binary mới có self-test 1.545 checks nhưng chưa có foreground pass mới.

## Đổi màu icon V/E — 06/10/2026

Thay hai màu nền icon khay hệ thống trong `native/windows_host.cpp`:
V cam `#EF6C00`, E xanh lá `#2E7D32`; chữ vẫn trắng. Đã dùng `--quit` trên
desktop thật và xác minh process đã thoát trước khi ghi đè exe.

Lệnh và kết quả thực chạy:

```powershell
$env:VG_BUILD_CACHE = Join-Path (Get-Location) '.cache\zig'
.\scripts\python.cmd scripts/build_windows.py
.\build\VietKeyboard.exe --self-test | Out-String
# Harness chạy ngoài desktop cô lập của sandbox:
.\build\VietKeyboard.exe --integration-test | Out-String
```

- Build Zig 0.13.0 x64: pass; native **1.545 checks pass**; foreground harness
  **8 cases pass** trên exe mới.
- Probe `.cache/icon-preview/render_icons.py` lấy đúng hàm `makeIcon` và
  initializer màu từ source, biên dịch/chạy GDI rồi render 32px/16px. Pixel
  nền đúng RGB `(239,108,0)` và `(46,125,50)`; kiểm tra ảnh hiển thị V/E rõ.
  Đây là render riêng, chưa chụp icon thực trên taskbar. Compiler probe có
  warning dllexport trong libunwind nhưng exit 0; build host không báo lỗi.
- Khởi động lại exe mới, CLI `--disable` báo English và `--enable` báo enabled;
  trạng thái cuối **13:48:19 (Asia/Saigon)**: `running enabled telex autocorrect
  hook-ready`. Shortcut tồn tại/target đúng, autostart tắt, UniKey không chạy.
- Hash exe cập nhật trong `docs/build.json`; hai DLL giữ hash cũ. Tạo lại ZIP
  bằng `scripts/package.py`, kiểm tra CRC/nội dung/hash; probe/cache/state/Git
  không vào gói. Không chạy lại Python, benchmark hoặc thử trong app khác vì
  chỉ thay màu icon; các bằng chứng ứng dụng/TSF trước giữ phạm vi cũ.

## Sửa lặp nguyên âm trong thanh địa chỉ Chrome — 06/10/2026

Người dùng báo gõ Chrome ra `thửu`. Đã tái hiện bằng phím Telex thật do công
cụ Windows gửi: `thuwr` trong omnibox ra `thuử`, trong input local ra `thử`.
Sau `thu`, Chrome bôi chọn đuôi inline autocomplete. Backspace trong delta
chỉ xóa đuôi gợi ý, để lại `u`; Unicode `ư` được chèn thêm. Engine riêng
`compose "thuwr tooi dduowcj "` vẫn trả `thử tôi được `.

Metadata trên **Chrome 154.0.8037.98**: process `chrome.exe`, framework
`Chrome`, class `OmniboxViewViews`, ID `view_1012`, Edit, writable,
không password và đang focus. Host chỉ chọn chiến lược mới khi nhận diện
đủ và `editableInput` cho phép. Shift+Left mở rộng vùng chọn ngược qua suffix
cần thay, rồi Backspace xóa một lần trước khi chèn Unicode. Khi không có gợi
ý, chỉ suffix trước caret được chọn; giữ nguyên chữ bên phải caret. Permission
và chiến lược được công bố cùng một atomic flags; refresh của cùng ô không
tạm revoke permit. Không gọi UIA/chờ COM hay đọc text/clipboard trong hook.

Đối chiếu cách chọn ngược trong
[source Chromium OmniboxViewViews](https://chromium.googlesource.com/chromium/src/+/HEAD/chrome/browser/ui/views/omnibox/omnibox_view_views.cc):
inline selection có anchor ở cuối display text, caret ở cuối user text.
Không áp dụng cách thay mới cho mọi HTML input hoặc browser khác; class/ID
khác vẫn dùng đường Backspace cũ, hoặc pass-through theo policy hiện có.

Lệnh thực chạy:

```powershell
.\build\VietKeyboard.exe --quit | Out-String
$env:VG_BUILD_CACHE = Join-Path (Get-Location) '.cache\zig'
.\scripts\python.cmd scripts/build_windows.py
.\build\VietKeyboard.exe --self-test | Out-String
.\scripts\python.cmd scripts/verify_vendor.py
# Harness trên desktop thật, cửa sổ test phải foreground:
.\build\VietKeyboard.exe --integration-test | Out-String
.\build\VietKeyboard.exe --inspect-focus | Out-String
```

- Zig 0.13.0 x64/O2: pass; vendor **19 tệp nguyên trạng**; native **1.558
  checks pass**. 13 regression mới kiểm tra giới hạn identity/safety của
  nhánh omnibox. DLL/engine/dictionary và source upstream không đổi.
- Foreground **13 cases pass**, gồm 8 ca cũ và 5 ca mới: prefix `thu`, đuôi
  autocomplete chọn ngược → `thử `, correction, undo, và gõ vào `abc XYZ`
  tại caret 4 → `abc thử XYZ`. Ca đầu bị mất foreground nên không tính pass;
  chạy lại đạt 13, và chạy lại trên binary cuối cũng đạt 13.
- Chrome dùng phím riêng lẻ `press_key`, không nhập sẵn chuỗi Unicode để
  thay cho kiểm thử Telex/VNI; chờ UI xử lý trước khi đọc kết quả fixture.
  Không nhấn Enter tìm kiếm/gửi chuỗi thử. Các output dưới được đối chiếu
  từ UI test, không phải log phím/văn bản trong sản phẩm.

| Ô/ca | Chuỗi phím hoặc thao tác | Kết quả |
|---|---|---|
| Omnibox có inline autocomplete | `thuwr ` | `thử ` |
| Omnibox câu đã báo lỗi | `thuwr gox owr ddaay xem cos looix khoong ` | `thử gõ ở đây xem có lỗi không ` |
| Omnibox VNI | `to6i d9u7o7c5 ` | `tôi được ` |
| Omnibox correction | `tooii ` | `tôi ` |
| Omnibox undo | Backspace ngay sau ca trên | `tôii ` |
| Omnibox English | `thuwr test ` | giữ nguyên |
| Omnibox giữa dòng | `abc XYZ`, caret 4, gõ `thuwr ` | `abc thử XYZ` |
| Input/textarea/contenteditable local | `thuwr tooi dduowcj ` | `thử tôi được ` |
| Readonly local | `--inspect-focus`, không đọc value | `readonly=1 permitted=0` |
| Password local trống | `--inspect-focus`, không nhập mật khẩu | `password=1 permitted=0` |

Fixture có thể mở lại: `tests/fixtures/chrome_input.html`. Probe metadata và
các artifact debug nằm trong `.cache`, không vào gói. Không thử lại Zalo,
Office, Notepad++ hoặc cài/bật TSF. Không chạy lại Python/benchmark vì engine,
correction, dữ liệu và thuật toán core không đổi; kết quả 24 tests/latency
trước vẫn là bằng chứng phiên trước, không phải số đo vừa chạy.

Hash exe cuối ở `docs/build.json`; gói ZIP được tạo lại với binary/source/docs
tương ứng: **84 tệp** khớp byte với repo, CRC và SHA256 ba binary khớp
manifest. Đóng tab thử riêng và restart host để xóa ngoại lệ undo fixture,
khôi phục enabled Telex/autocorrect. Shortcut/autostart và thời điểm bàn giao
được ghi trong STATUS. Không sửa cài đặt autocomplete của Chrome.

## Sửa ô tìm kiếm Google giữ nguyên Telex — 06/10/2026

Ảnh người dùng chỉ ô Google giữa tab mới và ô tìm kiếm đầu trang kết quả.
Tái hiện trên host trước sửa: `thuwr owr ddaay ` giữ nguyên ở ô tab mới.
UIA báo ComboBox (`50003`), framework Chrome, ValuePattern writable; host
chỉ chấp nhận Edit/Document hoặc composer Zalo đã nhận diện nên bỏ qua.
Đây là lỗi phân loại, khác lỗi xóa suffix trong omnibox native ở phiên trước.

Metadata chỉ đọc cờ, type/pattern/readonly và ID, không đọc text/value.
Hai ô Google quan sát có ID `input`/`ti6dpd`, nhưng policy cho phép theo
bằng chứng combobox nhập văn bản, không hardcode các ID đó.
Trong lúc thử fixture, `<select>` chỉ chọn cũng báo ValuePattern với
IsReadOnly=false. Bản cuối yêu cầu thêm TextEditPattern; dropdown thiếu
pattern này bị từ chối. TextEdit đơn lẻ hoặc metadata readonly thiếu/true
không đủ cho phép combobox. Strategy omnibox vẫn giới hạn ở native Edit.
Các lời gọi UIA ở worker; keyboard hook không chờ COM hoặc đọc nội dung.

Đối chiếu [Microsoft ComboBox control type](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-supportcomboboxcontroltype),
[Chromium provider](https://chromium.googlesource.com/chromium/src/+/refs/heads/main/ui/accessibility/platform/ax_platform_node_win.cc)
và [Chromium text-field combobox regression](https://chromium.googlesource.com/chromium/src/+/lkgr/ui/accessibility/platform/ax_platform_node_win_unittest.cc).
ValuePattern có thể hỗ trợ chọn giá trị; kết quả fixture thật là lý do cần
kết hợp TextEditPattern, không suy editable chỉ từ IsReadOnly=false.

Lệnh đã chạy (từ repo):

```powershell
.\build\VietKeyboard.exe --quit | Out-String
# Chờ/kiểm tra process đã thoát trước build cuối.
$env:VG_BUILD_CACHE = Join-Path (Get-Location) '.cache\zig'
.\scripts\python.cmd scripts/build_windows.py
.\build\VietKeyboard.exe --self-test | Out-String
.\scripts\python.cmd scripts/verify_vendor.py
# Chạy trên desktop thật; đưa cửa sổ harness lên foreground:
.\build\VietKeyboard.exe --integration-test | Out-String
.\build\VietKeyboard.exe --inspect-focus | Out-String
.\scripts\python.cmd scripts/package.py
.\scripts\python.cmd .cache/verify_chrome_package.py
```

Build cuối Zig 0.13.0 x64/O2 pass, native **1.571 checks pass**, vendor
**19 tệp nguyên trạng**; harness foreground **13 cases pass** trên binary
cuối. Thêm 13 policy checks cho combobox writable, thiếu safety/pattern/
readonly, password/readonly và giữ giới hạn strategy omnibox. Không đổi
engine/correction/dữ liệu, không chạy lại Python/benchmark/TSF smoke; các
kết quả đó vẫn là bằng chứng phiên trước.

Kiểm thử thực tế trên Chrome **154.0.8037.98**, bằng từng phím `press_key`;
không điền Unicode có dấu sẵn để thay phép thử engine. Chuỗi Unicode literal
chỉ dùng để điều hướng URL fixture/tab riêng. Không nhấn Enter tìm kiếm
chuỗi thử; mở lại URL trang kết quả đã có trong tab thử riêng và giữ nguyên
draft của tab gốc. Bảng dưới đối chiếu kết quả UI trên binary cuối:

| Ô/ca | Phím/thao tác | Kết quả |
|---|---|---|
| Google tab mới | `thuwr owr ddaay ` | `thử ở đây ` |
| Đầu trang kết quả Google | `sao laji khoong gox dduowcj owr ddaay ` | `sao lại không gõ được ở đây ` |
| Google VNI | `to6i d9u7o7c5 ` | `tôi được ` |
| Google correction | `tooii ` | `tôi ` |
| Google undo | Backspace ngay sau ca trên | `tôii ` |
| Google English | `thuwr test ` khi disable | giữ nguyên |
| Input/textarea role combobox local | `thuwr tooi dduowcj ` | `thử tôi được ` ở cả hai ô |
| Google metadata | TextEdit=1, ValuePattern writable, readonly known false | `permitted=1` |
| Readonly combobox local | ValuePattern readonly true, TextEdit=1 | `permitted=0` |
| Password combobox trống | IsPassword=true, không nhập mật khẩu | `permitted=0` |
| Dropdown select-only local | ValuePattern writable, TextEdit=0 | `permitted=0` |

Fixture `tests/fixtures/chrome_input.html` thêm input/textarea role combobox,
readonly/password combobox và `<select>`. Probe metadata/đầu ra harness ở
`.cache`, không đưa vào gói. Không thử lại Zalo/Notepad++/Office hoặc cài/bật
TSF. Bằng chứng này chưa xác minh mọi combobox/trang web/provider Windows;
provider thiếu bằng chứng sửa văn bản được cho phím đi qua nguyên trạng.

Đã đóng đúng tab thử, xác minh còn 7 tab ban đầu và draft gốc giữ nguyên.
Restart host để xóa ngoại lệ undo fixture; trạng thái cuối enabled Telex/
autocorrect/hook-ready lúc **14:52:37 (Asia/Saigon)**, shortcut đúng target,
autostart tắt, không UniKey. Hash binary cuối trong `docs/build.json`.
ZIP tạo lại: **84 tệp**, CRC pass, mọi source/docs/binary khớp byte repo và
SHA256 của ba binary khớp manifest; không chứa state/Git/cache/dữ liệu cá nhân.

## Hiệu năng

Chi tiết máy và toàn bộ kết quả ở `benchmark.json`; script chạy lại ở
`scripts/benchmark.py`. Kết quả lần đo initial sau warmup:

| Phép đo | Mẫu | p50 ms | p95 ms | p99 ms |
|---|---:|---:|---:|---:|
| Adapter engine một phím | 64.000 | 0,0013 | 0,0017 | 0,0032 |
| Boundary correction/gợi ý | 16.000 | 0,0008 | 0,0085 | 0,0088 |
| Đoạn ngắn tích hợp | 200 | 0,0919 | 0,1114 | 0,1279 |

Các số đo không gồm load DLL, tạo chỉ mục, debounce/render Tk hoặc giao tiếp
với ứng dụng Windows khác. Dictionary chỉ có 129 từ; cần đo lại khi tăng dữ
liệu. Không dùng benchmark này để khẳng định “nhanh như Gboard”.

## Giới hạn xác minh

Build Zig, source hash, CLI, core, regression và Tk smoke được kiểm tra tại
máy. Tk smoke khởi tạo cửa sổ ẩn, kiểm tra output, callback sửa lỗi và kích
thước yêu cầu. Host Windows có harness phím thật và kiểm tra bằng hình ảnh
trong Chrome; chưa đánh giá đầy đủ các trang web/ứng dụng Chromium khác.
Cấu hình CMake/Visual Studio và GitHub CI có scaffold nhưng chưa chạy.
TSF mới ở mức preview, chưa qua registration/UAC và ma trận ứng dụng. Chưa có
installer độc lập hoặc ký số; bước cài host hiện tại chỉ tạo shortcut
trỏ tới repo. Chưa thử Office hoặc corpus đại diện để đo tỷ lệ sửa sai.
Phần bảo vệ là quy tắc bảo thủ, không bảo đảm nhận diện mọi tên/tiếng Anh.
Autostart không bật; hỗ trợ Win32/Chromium đã nêu không chứng minh tương thích
mọi ứng dụng. Xem WINDOWS_INTEGRATION để biết các trường hợp pass-through.

## Sửa ngữ cảnh trái — 06/10/2026, 15:06–15:22 (Asia/Saigon)

Thêm rule/prefix trái cho hook/Python: 133 từ, 24 rule một từ, 8 typo/3 đích/
57 cặp prefix. Không đọc surrounding text/clipboard/log/corpus mạng.
TSF build lại với context opt-out, chưa cài/bật. Phạm vi: CONTEXT_CORRECTION.

Các lệnh đã chạy từ repo: `build/VietKeyboard.exe --quit` và xác minh process dừng
trên desktop thật; `scripts/python.cmd scripts/build_windows.py` và
`scripts/build_tsf.py` với `VG_BUILD_CACHE=.cache/zig`; vendor verification;
`-m unittest discover -s tests -v`; native `--self-test`; `scripts/test_tsf.py`;
`--integration-test` trên desktop thật; `scripts/smoke_demo.py`; `Kiem tra.cmd`;
`scripts/benchmark.py`; `--benchmark-context`; CLI `correct-text`/`correct --context`.

- Zig 0.13.0/O2/x64 build exe/TSF pass; DLL adapter và 19 vendor files không đổi.
- **36 Python tests, 1.852 native checks, 8 TSF smoke checks pass**. 15 ca phím
  dùng chung Python/native, 16 ca Unicode; thêm conflict/NFC/protection/known
  words/disabled/composing/backspace/reopen/undo/exceptions/bounded RAM/schema.
  Finalize không delimiter không cấp ngữ cảnh cho token tiếp theo.
- **26 foreground cases pass**: 13 ca cũ và câu mẫu, undo/ngoại lệ, English
  break/no-context/punctuation, Left/End reset, autocorrect off, VNI và nhánh
  reverse-inline. Chỉ gửi/đọc Edit thuộc exe. Lần đầu mất foreground trả code
  10, không tính pass. Lần sau output `.cache/context-harness.out` ghi đủ 26;
  computer-use chỉ kích hoạt cửa sổ fixture đã trả từ list_windows. Capture
  sau khi harness tự đóng báo không còn window; không coi là lỗi engine.
- Tk smoke ẩn pass, requested height **642px**; output câu mẫu và callback
  một từ/câu Unicode đúng. Không đóng demo cũ đang giữ DLL.
- CLI `correct-text` ra **tôi không biết các chữ...**; `correct --context tôi`
  trả reason **verified-context** và `không`. Thiếu context: **suggest-only**,
  giữ `khoogn`, gợi ý `không`. `--no-correct` giữ câu lỗi. Parity `tooii ` nay
  ra `tôi ` giống native. Undo ngữ cảnh trả `khôgn ` (chữ trước autocorrect),
  không phải phím Latin gốc; ngoại lệ trong RAM bị xóa khi restart host.
- Test schema ban đầu dùng tempfile bị ACL sandbox từ chối, đã đổi sang JSON
  in-memory để kiểm tra loader; lần chạy cuối pass. Cache/temp không vào ZIP.
- Benchmark p95 engine **0,0017ms**, boundary Python **0,0091ms**, context
  Python **0,0024ms**, native **0,0002ms** (10.000 samples matched prefix).
  Python gồm matched/unmatched/protected/known tokens; số đầy đủ benchmark.json.
  Không suy latency hook/UIA/SendInput/render hoặc precision ngôn ngữ từ số này.
- Host mới **15:20:32**: `running enabled telex autocorrect hook-ready`;
  shortcut đúng, autostart false, UniKey false. TSF chưa đăng ký/bật. Không
  thử lại ngữ cảnh trong Chrome/Zalo/Office; kết quả app trước là lịch sử.
- Ba SHA256 tại build.json; bảng sinh byte-identical khi tái tạo. ZIP tạo lại
  bằng package.py với source/docs/licenses/build, không Git/state/cache/runtime.
  Xác minh CRC, đủ 89 tệp khớp byte với repo và ba SHA256 binary khớp manifest: pass.

## Học/lưu từ cá nhân — 06/10/2026; bàn giao 16:05:21 (Asia/Saigon)

Phạm vi: hook Windows và Python, lựa chọn hoàn tác/cặp sửa/giữ từ tường minh;
file local `state/personal.tsv`. Ngữ cảnh vẫn chỉ RAM, không log câu/phím,
clipboard, đọc text app hoặc gửi mạng. TSF không nạp personal store, chưa
đăng ký/bật. Không đổi vendor/adapter DLL hoặc correction JSON.

Lệnh đã chạy từ repo: `--quit` và kiểm tra process dừng; Zig build_windows/
build_tsf với cache riêng; `Kiem tra.cmd`; `scripts/test_personal_native.py`;
`scripts/smoke_demo.py`; `scripts/benchmark.py`; `--integration-test` và
`--integration-test-learning` với `--wait-start`, sau foreground gọi
`--start-integration`. Xem PERSONAL_DICTIONARY cho cách chạy fixture tách biệt.

- **19 vendor files, 48 Python tests, 1.867 native checks, 8 TSF smoke checks
  và 28 native/Python persistence checks pass trên bản cuối.** Store chung
  Unicode UTF-8, native tạo file lock rỗng/Python khóa được, merge các writer
  đồng thời, toggle mới nhất, process mới, protect thay pair/relearn thay
  protect, forget, giới hạn, file hỏng được giữ và lỗi ghi tmp/thay file
  không làm mất bản cũ. Không I/O trong đường correction được kiểm tra.
- **26 cases foreground pass** tại `.cache/personal-final-baseline.out`.
  **10 checks học phím thật pass** tại `.cache/learning-final-first.out`:
  `tooii ` sửa thành `tôi `, Backspace trả `tôii `, chờ worker ghi rồi xóa
  ngoại lệ RAM vẫn giữ `tôii`; thêm pair `bizt → biết` và áp dụng; tắt học
  không lưu lần hoàn tác `khongg` mới. Process mới cùng file đạt **2 checks**
  tại `.cache/learning-final-restart.out`: `tooii bizt ` → `tôii biết `,
  lựa chọn và learning-off còn trên đĩa. File nằm dưới `.cache`, không state.
- Lần harness đầu mất foreground không tính pass. `--wait-start` mới giúp
  công cụ kích hoạt fixture trước khi timer chạy; vẫn giữ yêu cầu foreground/
  không có bộ gõ khác. Không dùng thay đổi đó để bỏ điều kiện test.
- Manager native trên binary cuối: ảnh và accessibility đúng bố cục, nhãn
  source/target đúng, path readonly cho chọn/copy, hướng dẫn không bị cắt.
  Đặt source `biztt`, target `biết`, bấm **Lưu cặp sửa**; UI chuyển “Đang lưu”
  thành “Đã lưu local · 3 mục”, TSV chứa pair. Chỉ dùng dữ liệu thử do host
  sở hữu; không thao tác nút xóa bằng UI hoặc sửa nội dung app khác.
- Tk smoke thật trong window ẩn pass, main content **675px**, manager yêu cầu
  height <=500px; callback lưu cặp/giữ từ thay pair, path readonly và callback
  correction câu đúng. Không đóng demo cũ của người dùng. Smoke tự dùng cache.
- Build sandbox có một lần AccessDenied, không tính pass. Sau xác minh exe
  đã thoát, build ngoài sandbox Zig 0.13.0/O2/x64/cache riêng pass; hash exe/TSF
  tại build.json. CMake/MSVC/CI chưa chạy. Self-test không chứng minh TSF đã
  hỗ trợ lựa chọn cá nhân hoặc mọi ứng dụng tương thích.
- Benchmark p95: engine **0,0016ms**, boundary Python **0,0099ms**, context
  Python **0,0043ms**, native **0,0010ms**, short paragraph **0,1541ms**.
  Warm core; không đo file writer/hook/UIA/SendInput/render hay dictionary
  cá nhân đầy 1.024 mục. Không suy precision hoặc latency app từ benchmark.
- Desktop thật **16:05:21**: `running enabled telex autocorrect hook-ready
  learning-on`; shortcut tồn tại/đúng target, autostart false, UniKey false.
  Host dùng file mặc định đã tạo với learning=true, 0 protected/0 replacement;
  không chứa token fixture. Chrome/Zalo/Office chưa thử lại trong phiên này.
- ZIP tạo lại bằng package.py, không chứa state/private dictionary/cache/
  compiler/Git; **94 tệp khớp byte với repo, CRC và ba SHA256 binary khớp
  manifest: pass** sau cập nhật tài liệu.

## Notepad++ — 06/10/2026; bàn giao 18:06:03 (Asia/Saigon)

Phạm vi: Notepad++ 8.9.7.0 đã cài, tab thử riêng, UTF-8/INS và autocomplete
của ứng dụng vẫn bật. Host hook; không cài/bật TSF, không thay engine/vendor/
correction JSON. File thử/học chỉ ở `.cache/notepad-plus-test/`, không vào ZIP.

Nguyên nhân thứ nhất: UIA Pane không qua policy Edit/Document/ComboBox nên
`tooi dduowcj ` giữ nguyên; inspect-focus permitted=0. Sửa bằng identity
Notepad++/Scintilla/native HWND khớp UIA và GET metadata native có timeout.
Nguyên nhân thứ hai: autocomplete ListBox phát focus cho mục đang chọn,
host tăng focus epoch và reset composition dù editor giữ keyboard focus.
Probe metadata tạm đã xác minh object=-4, child>0, HWND ListBox khác editor;
sau đó bỏ probe tạm khỏi source. Giới hạn ngoại lệ ở ListBox trong ListBoxX
cùng thread, owner frame, editor đã được phân loại và permit/focus còn đúng.
Win32 đưa owner là child editor lên top-level frame; hidden-window regression
kiểm tra chính quy tắc này và reject popup khác frame/class/thread/thiếu HWND.

Lệnh: `--quit` + kiểm tra process dừng trước build; `scripts/build_windows.py`;
`Kiem tra.cmd`; `--integration-test --wait-start` rồi giữ foreground fixture,
`--start-integration`; `--inspect-focus`; `--vni/--telex/--disable/--enable`;
gõ từng phím bằng computer-use trong tab riêng. Lưu results.txt qua Notepad++
rồi đối chiếu nội dung fixture trên đĩa; không lấy text từ tài liệu người dùng.

| Ca trên binary cuối | Kết quả quan sát và đối chiếu |
|---|---|
| Telex | `tooi dduowcj gox tieengs Vieetj ` → `tôi được gõ tiếng Việt ` |
| VNI | `to6i d9u7o7c5 ` → `tôi được ` |
| Autocorrect | `tooii ` → `tôi ` |
| Undo | Backspace ngay sau autocorrect → `tôii `; fixture store có `protect tôii` |
| English | Disable: `tooi dduowcj ` giữ nguyên; enable lại |
| Ngữ cảnh trái | `tooi khoogn bieets cacs chuwx ` → `tôi không biết các chữ ` |
| Chèn giữa dòng | Seed `A  Z`, đặt caret ở giữa → `A tôi  Z`, suffix được giữ |
| Reset con trỏ | `to`, Left/Right, `oi ` → `tooi `; không nối composition cũ |
| Readonly | Current Document readonly: scintilla-readonly=1, permitted=0; gõ `tooi ` không đổi text; writable lại permitted=1 |
| OVR | scintilla-insert-mode=0, permitted=0; đã khôi phục INS |

Tám ca nhập đã kiểm tra trên binary cuối; thêm hai ca metadata/bảo vệ ở trên.
Các bản trung gian nhận Pane nhưng chưa xử lý focus autocomplete vẫn lỗi,
không tính là pass. Một vài thao tác menu/modal qua công cụ gặp metadata hoặc
geometry không sẵn; đã reobserve và dùng tab fixture đã lưu để thử readonly.
Autocomplete không bị tắt; không thay thiết lập privacy/security của app/OS.

Kiem tra.cmd: **19 vendor files, 48 Python tests, 1.892 native checks,
8 TSF smoke checks và 28 persistence checks pass**. Thêm 25 native checks so
với 1.867 trước phiên (16 policy, 9 Win32 popup). Harness foreground bản cuối
**26 cases pass**, output `.cache/notepad-plus-test/integration.out`; không
suy từ harness Edit của host thành chứng minh cross-process mọi app.

Host bàn giao dùng personal file mặc định, enabled Telex/autocorrect/hook-ready/
learning-on. SHA256 state thật trước/sau bằng
`d9f2347015e13a403d46da30fff695ebda5e6178250189d701cfa8c657d816b6`.
Tab fixture đã lưu/đóng, trở lại tab gốc `new 15`. Start Menu/Startup đều
target đúng; Startup hiện có sẵn, phiên này không tạo/gỡ hoặc đổi lựa chọn.
UniKey không chạy. Hash exe cuối ở build.json; DLL/TSF không build lại vì
không tham chiếu input_policy/host thay đổi. Chrome/Zalo/Office không thử lại.

Chưa đánh giá plugin, encoding khác UTF-8, multiple/column input hoặc mọi
phiên bản Notepad++. Các mode không được hỗ trợ được bỏ qua; chưa đo latency
UIA/SendInput/render trong app. Core/data không đổi nên không chạy benchmark
lại. Xem WINDOWS_INTEGRATION cho API Scintilla và phạm vi ngoại lệ focus.

Gói cuối tạo lại bằng `scripts/package.py`: CRC pass, đủ **94 tệp khớp byte**
với repo và **ba SHA256 binary khớp manifest**. State/cache/Git/compiler và
file kết quả thử/từ điển cá nhân không được đóng gói.

## XArena 9.4 — 06/10/2026

- Người dùng gõ trong ô chat và quan sát `thuwr treen`, `tooi dduowjc` giữ
  nguyên khi Viet Keyboard by TD chạy quyền thường. Layout của thread XArena là English US
  `0x04090409`; lỗi không phải do layout hoặc công tắc Telex.
- Probe nền chờ đúng process: `Arena.exe`, foreground class
  `FLUTTER_RUNNER_WIN32_WINDOW`, focus class `FLUTTERVIEW`; policy báo
  `safe-window=0`, `permitted=0`, host-policy=30. Không đọc value/text.
- Token probe xác nhận XArena high integrity RID 12288 và Viet Keyboard by TD thường medium
  RID 8192. Binary XArena có chữ ký EV hợp lệ và manifest nhúng
  `requestedExecutionLevel level="requireAdministrator" uiAccess="false"`.
- Dừng host thường, người dùng tự chấp nhận UAC, khởi động cùng VietKeyboard.exe ở
  RID 12288. Người dùng xác nhận `tooi dduowcj ` → `tôi được ` trong ô chat.
  Đây là kiểm thử tay một ca Telex; chưa thử VNI/correction/undo/ngữ cảnh và
  không suy ra tương thích mọi control Flutter hoặc phiên bản XArena.
- Thêm launcher `Bat bo go XArena (Admin).cmd`; không sửa host/engine/data và
  không bỏ bảo vệ process quyền cao. Launcher/UAC/restart tự động chưa được
  chạy lại end-to-end vì host high đang phục vụ phiên XArena đã xác minh.
- Kiểm tra tĩnh xác nhận binary/launcher có trong repo, nhánh quyền thường trả
  non-admin đúng dự kiến. ZIP tạo lại có 95 tệp, CRC pass, chứa launcher và ba
  tài liệu README/STATUS/TEST_REPORT khớp byte; không chứa `.cache` probe.
- Thêm `Mo Viet Keyboard va XArena.cmd` để nối chuỗi UAC → dừng host → mở host high
  → xác nhận process Viet Keyboard by TD xuất hiện → mở XArena. Kiểm tra đường dẫn cài đặt
  hiện tại `C:\Program Files\XArena\Arena.exe` tồn tại; chưa chạy launcher
  end-to-end để không đóng phiên XArena/VietKeyboard high đang hoạt động của người dùng.
- Package sau thay đổi: 96 tệp, CRC pass, có launcher kết hợp và launcher chỉ
  bật bộ gõ; `.cache`/probe/state vẫn bị loại.

## Tự lưu cặp autocorrect và ngoại lệ — 06/10/2026

- Phạm vi: host hook Windows và `TypingSession` Python. Khi learning bật,
  correction đã áp dụng xếp/lưu cặp token trước→sau; undo ghi protect
  và xóa pair cùng source. `AutoReplace` nạp lại toggle mới nhất dưới
  lock, nên session stale không ghi được sau khi learning đã tắt.
- Guard context: chỉ lưu nếu corrector không có left-context vẫn cho cùng
  target. Regression `tôi khoogn` được sửa trong phiên nhưng không tạo
  cặp vô điều kiện cho `khoogn`/`khôgn`.
- Mọi I/O vẫn trên personal worker; callback hook chỉ validate token 1–32 chữ
  cái và xếp mutation giới hạn. Không thêm keylog, câu, app, timestamp,
  surrounding text, clipboard, network hay policy cho ô bị từ chối.
- Thoát host và xác minh process dừng trước build. Zig 0.13.0/O2/x64
  build pass. `Kiem tra.cmd`: **19 vendor files**, **50 Python tests**,
  **1.906 native checks**, **8 TSF smoke checks**, **28 persistence checks** pass.
- Foreground learning harness dùng file riêng
  `.cache/auto-learning-ce2a0370984d437faf7df6bc087e5ff4/personal.tsv`:
  lần đầu **11 checks pass**, gồm quan sát pair `tôii → tôi` trước
  undo, sau đó protect thay pair và learning-off chặn ghi; process thứ hai
  **2 restart checks pass**. Fixture không dùng/ghi `state/personal.tsv` thật.
- Không chạy lại foreground harness thường 26 ca, benchmark hoặc ma trận
  Chrome/Zalo/Notepad++/XArena/Office vì engine, data và input policy không đổi.
- Rà soát sau đó bỏ nhánh xóa exception khi nhận kết quả AutoReplace,
  ngăn pair đến muộn tạm ghi đè undo mới hơn. Build/self-test/regression
  lại pass như trên. Ba lần rerun foreground binary cuối (hai auto-start,
  một `--wait-start`) đều bị loại vì cửa sổ test mất focus; không coi là
  fail engine và không ghi đè bằng chứng 11+2 pass trước thay đổi thứ tự này.
- Host bản mới được bật lại bằng launcher chính với personal file mặc định;
  `--status` binary cuối lúc 19:36:04 báo
  `running enabled telex autocorrect hook-ready learning-on`.
- Package cuối: **103 tệp**, CRC pass, README/STATUS/TEST_REPORT/build.json
  khớp repo và ba SHA256 binary khớp manifest; không có state/cache/Git.

## Microsoft Word — 06/10/2026

- Ảnh người dùng cho thấy Word giữ nguyên chuỗi Telex. Kiểm tra ban đầu xác
  nhận `WINWORD.EXE` đang mở nhưng Viet Keyboard by TD không chạy; sau khi bật host,
  `--status` báo `running enabled telex autocorrect hook-ready learning-on`.
- Probe màn hình Start của Word trả focus `NetUIHWND`, phần tử ListItem và
  ancestor `NetUIFullpageUIWindow`; policy vẫn từ chối. Không dùng metadata
  này để cấp quyền cho vùng soạn thảo.
- Thêm nhánh Word fail-closed: chỉ nhận `WINWORD.EXE`, HWND focus `_WwG`, có
  ancestor UIA Document cùng process, TextPattern/DocumentRange và thuộc tính
  readonly đọc được bằng false. Password, readonly, thiếu pattern/thuộc tính,
  sai process/class/document đều bị từ chối; dùng Unicode delta thông thường.
- Build Zig 0.13.0/O2/x64 pass. `Kiem tra.cmd`: **19 vendor files, 50 Python
  tests, 1.906 native checks, 8 TSF smoke checks và 28 persistence checks**.
  Harness chung lần chạy lại mất foreground nên không tính pass và không ghi
  đè bằng chứng 26 ca trước.
- Computer-use không trả native app/window trong phiên này, nên chưa gõ tự
  động vào trang Word để xác nhận end-to-end. Nhánh Word được ghi là đã triển
  khai/regression pass, chưa ghi là foreground pass cho tới khi người dùng thử.

## Chẩn đoán typo mới không tự học — 07/10/2026

- Input từ ảnh: `neesuu looixi suwa`; kỳ vọng của người dùng:
  `nếu lỗi sửa`. Host báo enabled/Telex/autocorrect/hook-ready/learning-on;
  personal header báo learning=1. Chỉ đếm kind trong file thật, không in token.
- CLI trên personal fixture riêng: `compose "neesuu looixi suwa "` cho
  `neesuu looixi sưa `; ba lệnh `correct` đều trả `unknown-latin`, unchanged,
  không suggestions. `compose "neeus looix suwra "` cho `nếu lỗi sửa `.
- `rules.json`/`context_rules.json` không có ba source này; dictionary chỉ
  có target `nếu`, `lỗi`, `sửa`. Auto-learning được gọi sau một
  `Decision.changed`; token unknown không tạo decision thay đổi, nên không có
  pair để ghi. Đây là giới hạn thiết kế, không phải toggle/file học hỏng.
- Không thay source/binary/personal state, không benchmark/regression. Chỉ cập
  nhật tài liệu để nói rõ auto-learning không suy ra target mới.

## Suy luận typo mới và persistence — 07/10/2026

- Triển khai canonical Telex và bảng candidate sinh từ dictionary cho Python/C++.
  Chỉ tự sửa ứng viên duy nhất đủ mạnh khi learning bật; Unicode lỗi dấu dùng
  accent skeleton và edit distance nhỏ. Các bảo vệ hiện có chạy trước suy luận.
- `Kiem tra.cmd` pass: 19 tệp upstream, **53 Python tests**, **1.915 native
  checks**, 8 TSF self-test và 28 kiểm tra persistence native/Python.
- `VietKeyboard.exe --integration-test` pass **27 cases**, gồm
  `neesuu looixi suwa ` → `nếu lỗi sửa ` qua hook/SendInput thật.
- Hai process `--integration-test-learning` dùng một file UUID dưới `.cache`:
  lần đầu **13 checks pass**, lần restart **2 checks pass**; xác nhận ba cặp
  suy luận được lưu, ngoại lệ/learning-off sống qua restart và learning-off
  không ghi lựa chọn tự động mới. Không chạm `state/personal.tsv` thật.
- `scripts/benchmark.py` sau warmup: p95 engine 0,0017ms, boundary Python
  0,0069ms, context Python 0,0044ms, context native 0,0010ms. Phép đo không
  gồm hook/UIA/SendInput/render và không suy ra chất lượng ngôn ngữ thực tế.
- Binary: VietKeyboard.exe SHA256
  `531b1e48357c1f109d6acd83c766b23c62da7444cab4139970d4da7833b5b1a9`;
  VietKeyboard.TSF.dll SHA256
  `f4d73b8a3ed91b34335e85798b9ba68baf3827fee03a571b6f3841d69195e833`;
  engine DLL không đổi.

## Hàng chờ từ nghi ngờ có ngữ cảnh — 07/10/2026

- Codec personal v1 nhận thêm record `review source suggestion context` và
  `dismiss source suggestion`;
  context rỗng hoặc tối đa 3 token chữ thường chuẩn NFC, không giới hạn riêng
  theo số hàng. C++/Python
  cùng đọc/ghi; phê duyệt/protect xóa review/dismiss của source. Dismiss chuyển
  review sang tập chặn đúng cặp; restore bỏ cặp khỏi tập chặn.
- Host chỉ tạo review khi token được giữ nguyên và có gợi ý local. Self-test
  xác nhận `tôi nguoif ` vẫn giữ nguyên nhưng tạo `nguoif → người | tôi`.
  Python session, restart codec, learning-off, dismiss và approve đều có regression.
- `Kiem tra.cmd` pass: 19 vendor files, **55 Python tests**, **1.920 native
  checks**, 8 TSF checks và **35 persistence checks**. `scripts/benchmark.py`
  p95 engine 0,0017ms; boundary 0,0069ms; context Python 0,0044ms; native 0,0010ms.
- `scripts/smoke_demo.py` pass sau khi xác minh Treeview ba cột và các callback
  cho phép học/giữ nguyên trên fixture local.
- Foreground harness binary cuối không được tính: ba lần test thường và một
  lần learning đều báo `Test window lost focus`, kể cả `--wait-start`.
  Computer Use không trả native window sau restart. Đây là giới hạn môi trường
  kiểm thử, không được diễn giải thành pass/fail chức năng hook.
- Bỏ hard cap 256 review theo yêu cầu; regression Python và native đều
  roundtrip 300 source khác nhau, cùng source vẫn giữ đúng một hàng mới nhất.

## Căn giữa cửa sổ Từ điển cá nhân — 07/10/2026

- Thay vị trí `CW_USEDEFAULT` bằng phép tính theo work area của màn hình gần
  con trỏ: tâm ngang 50%, tâm dọc 50% (nằm giữa dải 30%–70%). Kích thước
  790×690 được giữ nguyên; chỉ co theo work area nếu màn hình nhỏ hơn.
- Build host Zig 0.13.0/O2/x64 pass. `VietKeyboard.exe --self-test` đạt **1.922
  checks**, gồm ca căn giữa trên work area lệch gốc và ca giới hạn theo màn
  hình nhỏ. Không chạy lại foreground typing harness vì không đổi hook,
  SendInput, engine, data hoặc input policy.
- Kiểm tra runtime bằng Win32 API trên chính cửa sổ đã build: work area
  `0,40–2560,1440`, window rect `885,395–1675,1085`; tâm X đều là `1280`,
  tâm Y ở đúng `0,5` chiều cao work area. `--status` sau khi mở manager:
  `running enabled telex autocorrect hook-ready learning-on`.
- SHA256 `VietKeyboard.exe`:
  `5540a999ee35c7accca3598999053e2d4a43bc5f4a5e66377688c7733e81ab6b`.

## Trả focus sau thao tác từ điển cá nhân — 07/10/2026

- Sửa manager native để ghi nhớ danh sách và chỉ số trước thao tác. Khi worker
  trả kết quả, UI mới refresh, chọn dòng kề phù hợp và gọi focus về bảng.
  Approve/protect đồng thời nạp source/target của dòng nghi ngờ kế tiếp.
- `VietKeyboard.exe --self-test`: **1.925 checks pass**, thêm ba regression cho
  giữ chỉ số giữa bảng, lùi về dòng trước khi xóa dòng cuối và bảng rỗng.
- `scripts/test_personal_focus.py`: **6 checks pass** trên cửa sổ/worker thật
  với fixture `.cache`: approve và protect đều focus/chọn/nạp dòng review kế;
  forget dòng cuối focus lại bảng learned và chọn dòng trước.
- `Kiem tra.cmd` tổng hợp pass: 19 vendor files, 55 Python tests, 1.925 native
  checks, 8 TSF checks, 35 persistence checks và 6 focus integration checks.
  Không dùng file cá nhân thật; không chạy lại foreground typing harness vì
  không đổi hook, SendInput, engine, correction data hoặc input policy.
- SHA256 `VietKeyboard.exe`:
  `0ab06a5f401d3472c993d1d23f4f6427c620f8fee28f3855fb3002a971511e8e`.
- Trong lần đóng gói đầu, `.sentry-native` xuất hiện trong cây repo và có file
  đang khóa nên `package.py` dừng với `PermissionError`; ZIP dở không được
  tính là kết quả. Đã thêm `.sentry-native` vào bộ lọc package/`.gitignore`,
  tạo lại ZIP và xác minh **98 tệp**, CRC cùng nội dung byte-for-byte đều pass.
- Host quyền quản trị cũ không nhận lệnh từ phiên quyền thường do UIPI. Đã gọi
  `Bat bo go XArena (Admin).cmd`; sau khi UAC được chấp nhận, launcher dừng
  tiến trình cũ và mở đúng binary mới lúc **14:05:15**, PID 27180,
  `Responding=True`, không đặt biến file fixture. `--status` từ tiến trình
  quyền thường vẫn bị chặn, nên không suy diễn mode/hook/learning sau relaunch.

## Rà soát và nâng cấp host 0.3.0 — 05/11/2026

Windows 11 26300 x64, Python 3.12 (launcher dự án), Zig 0.13.0, O2. Binary
`640d31d3198db9d0d53da7a8e75ed134cc6e143373eccb8f365d3d006c4d86e9`.

Sửa sai đo qua `Composition`/`Corrector` thật, mỗi từ gõ Telex chuẩn rồi Space. Corpus: văn xuôi
trong docs (bỏ code span) cộng từ thông dụng do dự án soạn, 813–816 từ; tiếng Anh lấy từ tài liệu
Python chuẩn và danh sách tự soạn, 2.426 từ. Đây không phải corpus độc lập trên văn bản người dùng.

| Chỉ số | Trước | Sau |
|---|---|---|
| Từ Việt đúng bị đổi | 85 (10,4%) | 0 |
| Từ Việt đúng vào hàng chờ | 635 (78,1%) | 7 (0,9%) |
| Từ Anh bị `correct()` đổi | 12 (0,5%) | 3 (0,1%): `tree`, `teen`, `deer` |
| Từ Anh vào hàng chờ | 271 (11,2%) | 11 (0,5%) |

Ba từ Anh còn lại chỉ xảy ra khi gọi `correct()` trực tiếp. Khi gõ thật, UniKey đã biến chúng
thành `trê`, `tên`, `dể` trước đó, giới hạn cũ của Telex.

Kiểm tra cấu trúc âm tiết: 690 token có dấu trong docs, chỉ từ chối `ngừoi`, `đươc`, `tôii`.
133 từ điển và mọi target rule đều hợp lệ. Hàng chờ thật giảm từ 889 xuống 27 hàng (state D),
826 xuống 23 (state C) trước khi gộp.

Lệnh và kết quả trên binary cuối:

- `scripts/test_integration.py`: 32 ca phím thật, học 17, restart 2; log có `host.start`,
  `stats reason=exit`, `host.stop` và không chứa chữ đã gõ.
- `Kiem tra.cmd` exit 0: vendor 19, Python 67, native 3.389, TSF 8, personal 64, focus 6,
  log 8 kiểm tra xoay vòng + 18 lệnh ghi không nhận biến chứa chữ đã gõ.
- `scripts/smoke_demo.py` pass; `scripts/benchmark.py` ghi `docs/benchmark.json`.
- Host mới, lấy mẫu 75 giây gần như rảnh: 0,29% một luồng; host cũ lấy mẫu 10 giây: 1,40%,
  trung bình 8 giờ dùng thật 2,3%. Hai số không cùng tải nên chỉ để so sánh tương đối.

Chưa thử: ứng dụng thật trên binary này, host quyền admin, launcher XArena với XArena thật,
thức dậy sau sleep và trường hợp Windows gỡ hook thật. Xem STATUS.
