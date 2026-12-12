# Viet Keyboard by TD

Bộ gõ tiếng Việt cho Windows hướng đến trải nghiệm sửa lỗi thuận tiện như Gboard.
MVP 0.2 chạy local, không AI: **bộ gõ Windows native dùng engine UniKey thật,
Telex/VNI và autocorrect bảo thủ**. Repo có thêm **TSF 0.3-preview** dùng lại
chính engine/correction đó qua composition và edit session. Có demo Python để phát triển từ điển và
gợi ý edit distance. Không tải nội dung gõ lên mạng.

Các chat tiếp nối đọc [AGENTS.md](AGENTS.md) và [STATUS.md](STATUS.md) trước
khi sửa code. Trạng thái kiểm thử/cài đặt trong STATUS là lần xác minh gần
nhất; kiểm tra lại trạng thái chạy trong phiên mới.

## Dùng bộ gõ Windows

Nhấp đúp **`Bat bo go Windows.cmd`**. Bản Windows x64 `build/VietKeyboard.exe` đã
được build, chạy độc lập không cần Python. **`Cai bo go Windows.cmd`** tạo
lối tắt **Viet Keyboard by TD** trong Start Menu, trỏ tới thư mục dự án này.

Thoát bộ gõ khác và giữ layout Windows **English US** trước khi dùng.
**Ctrl+Shift+Space** bật/tắt tiếng Việt; **Ctrl+Shift+F12** thoát bộ gõ.
Biểu tượng **V nền cam** báo tiếng Việt bật; **E nền xanh lá** báo chế độ English.
Nhấp phải biểu tượng ở khay hệ thống để chọn Telex/VNI, tắt sửa lỗi,
mở ô thử hoặc chọn khởi động cùng Windows. Khi học bật, cặp autocorrect
đã áp dụng được lưu local; Backspace ngay sau lần sửa khôi phục từ cũ
và thay cặp đó bằng ngoại lệ giữ nguyên qua restart.
Khởi động cùng Windows mặc định tắt.

### Cài trên máy khác

Chép `VietKeyboard-Setup-<phiên bản>.exe` sang máy Windows 10/11 x64 rồi nhấp đúp.
Trình cài (giao diện tiếng Anh) không cần quyền admin. Nó cài vào
`%LOCALAPPDATA%\Programs\Viet Keyboard by TD`, tạo lối tắt Start Menu và có
mục gỡ trong **Settings → Apps → Installed apps**. Ô "Khởi động cùng Windows"
mặc định tắt. Cài đè bản mới hoặc gỡ cài đặt đều tự tắt bộ gõ đang chạy. Gỡ cài
đặt giữ lại từ điển cá nhân ở `%LOCALAPPDATA%\VietKeyboard`; muốn xoá hẳn thì xoá
thư mục đó. Bản cài chưa ký số, nên SmartScreen có thể hiện "Windows protected
your PC": bấm **More info → Run anyway**. Gói chỉ có host hook, không có TSF preview.

Build trình cài (cần Inno Setup 6: `winget install --id JRSoftware.InnoSetup -e --scope user`),
sau khi đã build `build\VietKeyboard.exe` từ HEAD và commit hết thay đổi:

```powershell
python scripts/build_installer.py   # → .work\releases\VietKeyboard-Setup-<phiên bản>.exe
```

Script lấy phiên bản từ `native/host/constants.hpp` và từ chối build nếu exe báo
phiên bản khác hoặc còn thay đổi chưa commit. Gói kèm `source\` là `git archive`
của HEAD (source tương ứng theo GPL). `--allow-dirty` chỉ dùng để build thử.

**`Thu go Windows.cmd`** mở ô thử nhận phím thật. Hướng dẫn, phạm vi tương
thích và cách gỡ ở [docs/WINDOWS_INTEGRATION.md](docs/WINDOWS_INTEGRATION.md).
Caps Lock vẫn dùng được với Telex/VNI: `TOOI` → `TÔI` và `DDUOWCJ` → `ĐƯỢC`.

| Tệp chạy | Tác dụng |
|---|---|
| `Bat bo go Windows.cmd` | Bật bộ gõ nền |
| `Bat bo go XArena (Admin).cmd` | Khởi động lại Viet Keyboard by TD quyền quản trị để gõ trong XArena |
| `Mo Viet Keyboard va XArena.cmd` | Khởi động Viet Keyboard by TD quyền quản trị, sau đó mở XArena |
| `Thu go Windows.cmd` | Mở ô thử phím Windows |
| `Tat bo go Windows.cmd` | Thoát Viet Keyboard by TD |
| `Cai bo go Windows.cmd` | Tạo shortcut Start Menu cho người dùng hiện tại |
| `Go loi tat Windows.cmd` | Thoát/gỡ shortcut thuộc exe này, giữ source và thiết lập |
| `Mo Viet Keyboard.cmd` | Mở demo Python/Tk để phát triển correction |
| `Kiem tra.cmd` | Kiểm tra vendor, Python regression, host và TSF self-test |
| `Cai bo go TSF thu nghiem.cmd` | Chép TSF preview vào `%ProgramFiles%\VietKeyboard` rồi đăng ký bằng UAC; không tự bật profile |
| `Go bo go TSF thu nghiem.cmd` | Gỡ đăng ký TSF preview bằng UAC |

Từ PowerShell, chạy các lệnh sau **tại thư mục dự án**:

```powershell
& '.\Bat bo go Windows.cmd'
.\build\VietKeyboard.exe --status | Out-String
.\build\VietKeyboard.exe --telex | Out-String
.\build\VietKeyboard.exe --vni | Out-String
.\build\VietKeyboard.exe --enable | Out-String
.\build\VietKeyboard.exe --disable | Out-String
.\build\VietKeyboard.exe --quit | Out-String
```

Pipe `Out-String` giúp PowerShell chờ lệnh GUI exe hoàn tất và hiển thị output
CLI. `--status` báo mode, autocorrect, hook và công tắc học, thêm `elevated` khi host
chạy quyền quản trị; `not-running` nghĩa là host đã thoát. `--diagnostics` in phiên
bản, đường dẫn exe, thiết lập, từ điển cá nhân và nhật ký. Sau khi khởi động lại
Windows, mở lại bằng Start Menu nếu autostart tắt.

## Nhật ký hoạt động

Viet Keyboard by TD ghi nhật ký tại **`%LOCALAPPDATA%\VietKeyboard\logs\viet_keyboard.log`**. Mở nhanh bằng
menu khay **Mở nhật ký hoạt động**. Tối đa 3 file, mỗi file 512 KiB, tự xoay vòng.

| Có ghi | Không bao giờ ghi |
|---|---|
| Khởi động/thoát, phiên bản, đường dẫn exe, quyền quản trị | Phím, chữ đã gõ, từ cá nhân |
| Đổi chế độ, cài lại hook, thức dậy sau sleep | Clipboard, tiêu đề cửa sổ, nội dung ô nhập |
| Lỗi SendInput, ngoại lệ, lỗi lưu từ điển, crash (mã lỗi và địa chỉ) | Minidump, vì bộ nhớ có thể chứa từ đang gõ |
| Bộ đếm cộng dồn mỗi 30 phút và khi thoát | Tên ứng dụng (trừ khi bật `log_detail=1`) |

Dòng `stats` giải thích vì sao một phím không được xử lý: `policy_denied` (ô nhập bị
từ chối), `policy_stale` (kết quả phân loại quá cũ), `pass_layout` (không phải layout
English US), `mid_word_resets` (đổi focus giữa từ), `hook_max_us` (callback chậm nhất).

Trong `windows.ini` cùng thư mục: `logging=0` tắt nhật ký; `log_detail=1` thêm tên
process và quyết định cho phép/từ chối để chẩn đoán “không gõ được trong app X”, không
có tiêu đề hay nội dung. Khởi động lại host sau khi đổi. `.sentry-native` trong thư mục
repo là của XArena (`Arena.exe`), không phải của Viet Keyboard by TD, và an toàn để xóa.

Ô soạn tin Zalo PC có đường nhận diện riêng: chỉ xử lý `richInput` của
`Zalo.exe` khi accessibility xác nhận ô được focus, không phải mật khẩu và
cho phép nhập. Đã kiểm tra metadata Zalo PC 26.9.10; trên bản 26.10.10,
người dùng xác nhận `tooi dduowcj ` → `tôi được ` trong ô chat thường và ô
lời nhắn của bảng **Chia sẻ**. Ô Chia sẻ dùng nhánh metadata MSAA khi không
có ValuePattern. Phạm vi kiểm thử xem [docs/TEST_REPORT.md](docs/TEST_REPORT.md).

**Notepad++ 8.9.7** đã thử với UTF-8, chế độ **INS** và autocomplete bật:
Telex/VNI, tự sửa/hoàn tác, English, ngữ cảnh và gõ giữa dòng. Host chỉ nhận
đúng editor Scintilla có metadata an toàn và cờ cho phép ghi. Readonly,
OVR, nhiều con trỏ hoặc vùng chọn cột được cho phím đi qua nguyên trạng.

Microsoft Word có nhánh nhận diện hẹp cho editor: đúng `WINWORD.EXE`, HWND
focus `_WwG`, có ancestor UIA `Document` cùng process và TextPattern xác nhận
`readonly=false`. Màn hình Start, Protected/readonly hoặc metadata thiếu vẫn
được cho phím đi qua. Nhánh này đã qua regression; lần gõ foreground trên Word
cần người dùng xác nhận thêm, xem STATUS/TEST_REPORT.

## Demo phát triển autocorrect

Nhấp đúp **`Mo Viet Keyboard.cmd`** trong thư mục dự án. DLL Windows x64 đã được build.
Launcher dùng Python đi kèm Codex nếu có, hoặc Python 3.10+ qua `py`.
Không cần cài thư viện Python bổ sung; bản Python cần có Tkinter.

Ô phím nhập nhận phím Latin. Khi thử, tắt tiếng Việt của bộ gõ đang chạy bên
ngoài, gồm UniKey hoặc Viet Keyboard by TD native, để tránh biến đổi phím hai lần.
Chọn `telex`, `vni`, hoặc `english` trong cửa sổ.
Chế độ English giữ nguyên nội dung. Ô “Thử sửa từ đã có dấu” cho phép thử riêng
các lỗi Unicode như `ngừoi`, `đươc`, `tôii`.

```powershell
# Chạy từ thư mục dự án, với Python 3.10+.
python -m viet_keyboard compose "tooi dduowcj gox tieengs Vieetj "
# tôi được gõ tiếng Việt
python -m viet_keyboard compose "to6i d9u7o7c5 " --method vni
# tôi được
python -m viet_keyboard correct "ngừoi"
python -m viet_keyboard correct "đươc"
python -m viet_keyboard correct "tôii"
python -m viet_keyboard compose "hello FPT HPG VN30 "
python -m viet_keyboard compose "as test tôii " --method english
python -m viet_keyboard correct "tôii" --protect "tôii"
```

CLI `correct` xử lý **một token Unicode**; `compose` xử lý chuỗi phím và ranh
giới từ. Trong demo, sửa lỗi khi nhập khoảng trắng. Nút hoàn tác khôi phục lần
sửa cuối và lưu ngoại lệ lâu dài nếu công tắc học bật.

## Sửa lỗi theo ngữ cảnh trái

Host Windows hook và demo/CLI đã có bước đầu: gõ
`tooi khoogn bieets cacs chuwx...` → **`tôi không biết các chữ...`**.
Chỉ giữ tối đa 3 từ hợp lệ vừa gõ trong RAM, dùng rule typo/cụm đã khai báo;
`khoogn` đứng riêng hoặc sau English/dấu ngắt câu giữ nguyên. Có 8 typo cho
3 từ đích `không`, `biết`, `hiểu`; chưa có mô hình hiểu câu tổng quát.
Không đọc nội dung quanh con trỏ hay clipboard. Đổi focus/con trỏ/mode,
shortcut, Backspace và dấu câu ngắt ngữ cảnh. TSF preview tắt ngữ cảnh mới.

```powershell
.\scripts\python.cmd -m viet_keyboard correct-text "tôi khoogn biết các chữ..."
# tôi không biết các chữ...
.\scripts\python.cmd -m viet_keyboard correct "khoogn" --context "tôi"
```

`correct-text` sửa câu Unicode đã có mà không chạy Telex lại. Ô thử Unicode
trong demo nhận cả câu. Backspace ngay sau sửa trong native khôi phục chữ
Unicode trước autocorrect (ví dụ `khôgn `) và nhớ ngoại lệ qua restart nếu học bật.
Phạm vi, dữ liệu và cách thêm rule tại [CONTEXT_CORRECTION](docs/CONTEXT_CORRECTION.md).

## Học và lưu từ lâu dài

Nhấp phải biểu tượng V/E → **Từ điển cá nhân...** để xem/thêm/xóa
cặp từ sai → từ đúng, ngoại lệ và **bảng từ nghi ngờ**. Bảng có ba cột:
từ đã gõ, gợi ý local và tối đa 3 từ ngữ cảnh trái do Viet Keyboard by TD vừa gõ.
Chọn một hàng để điền sẵn, sửa gợi ý nếu cần rồi bấm **Cho phép học cặp này**;
cũng có thể giữ nguyên hoặc chuyển cặp sang danh sách **Đã loại khỏi hàng chờ**.
Cả **Cho phép học cặp này** và **Không tự sửa từ này** sẽ chọn sẵn dòng nghi
ngờ kế tiếp và trả focus về bảng để duyệt liên tục. **Xóa lựa chọn đã học**
cũng trả focus về danh sách, chọn dòng kế tiếp hoặc dòng trước nếu vừa xóa
dòng cuối.
Cặp đã loại không được gợi ý lại; chọn nó và bấm **Gợi ý lại** để cho phép
quay lại hàng chờ khi gặp lần sau. **Học và lưu hàng chờ** mặc
định bật: mỗi autocorrect an toàn đã áp dụng sẽ lưu cặp token; Backspace
ngay sau đó khôi phục từ cũ và chuyển thành ngoại lệ. Rule chỉ đúng nhờ
ngữ cảnh không được lưu thành cặp vô điều kiện. Tắt học chặn cả hai.
Khi học bật, corrector còn có thể suy ra một lỗi Telex/dấu mới nếu từ đích
thuộc từ điển, đủ phổ biến và là **ứng viên tốt nhất duy nhất**. Lần đầu
`neesuu looixi suwa ` được sửa thành `nếu lỗi sửa ` rồi lưu cặp để dùng lại.
Trường hợp mơ hồ vẫn giữ nguyên; hệ thống không quan sát việc bạn sửa văn bản
sau đó. Có thể thêm cặp tường minh trong Từ điển cá nhân khi cần.

**Từ đúng cấu trúc âm tiết tiếng Việt không bao giờ bị tự đổi và không vào hàng
chờ:** `cô`, `cửa`, `mời`, `đừng`, `nam` giữ nguyên, vì chúng khác `có`, `của`,
`mới`, `đúng`, `năm` về nghĩa và chỉ ngữ cảnh mới phân biệt được. Hàng chờ chỉ còn
token sai cấu trúc (`nafyu`, `chwua`) và từ thường gặp bị thiếu dấu (`khong`, `biet`).
Muốn `vao` luôn thành `vào`, hãy duyệt cặp đó trong bảng; lựa chọn của bạn được giữ.

Dữ liệu nằm ở **`%LOCALAPPDATA%\VietKeyboard\personal.tsv`**, dùng chung giữa mọi bản
exe, quyền thường/quản trị, host native và demo/CLI. Lần chạy đầu tự nhập từ
`%LOCALAPPDATA%\VietGPT` (tên cũ trước khi đổi thành Viet Keyboard by TD) hoặc `state/` cũ cạnh exe,
chuyển các cặp sửa từ hợp lệ về hàng chờ và không đổi file cũ.
Ngoài cặp/ngoại lệ, hàng chờ chỉ lưu token nghi ngờ,
một gợi ý và tối đa 3 token ngữ cảnh trái; không lưu toàn câu, chuỗi phím,
tên app, thời điểm hay clipboard, không gửi mạng. File cá nhân được
loại khỏi ZIP phân phối.
Windows native ghi trên worker riêng, hook chỉ dùng dữ liệu RAM.

```powershell
.\build\VietKeyboard.exe --personal-dictionary | Out-String
.\build\VietKeyboard.exe --learn "bizt" "biết" | Out-String
.\build\VietKeyboard.exe --protect-word "tôii" | Out-String
.\build\VietKeyboard.exe --list-learned | Out-String
.\build\VietKeyboard.exe --forget-word "bizt" | Out-String
.\build\VietKeyboard.exe --learning-off | Out-String
.\build\VietKeyboard.exe --learning-on | Out-String
.\build\VietKeyboard.exe --audit-learned | Out-String
.\build\VietKeyboard.exe --merge-personal "C:\ban-sao\personal.tsv" | Out-String
```

CLI dùng được khi host không chạy. `--audit-learned` liệt kê cặp sửa từ hợp lệ; thêm
`--apply` để chuyển chúng về hàng chờ và dọn hàng nhiễu, có file `.bak-` kèm thời
điểm. `--merge-personal` gộp một bản sao khác; ngoại lệ thắng cặp sửa của cùng từ. Source là token Unicode, không phải chuỗi
phím Telex/VNI. Bảo vệ English/chữ hoa/code/từ hợp lệ vẫn có ưu tiên. TSF
preview chưa nạp lựa chọn cá nhân. Giới hạn, sao lưu, CLI Python và kiểm thử
tại [PERSONAL_DICTIONARY](docs/PERSONAL_DICTIONARY.md).

## Đã có trong MVP

- Telex/VNI bằng bản UniKey vendored, adapter C ABI và DLL x64.
- Host Windows C++ chạy nền, tray menu, hotkey, shortcut Start Menu, hoàn tác;
  UI Automation kiểm tra metadata ô nhập trên thread riêng, bỏ qua password,
  readonly, ứng dụng quyền cao hơn và ô không xác định được.
- 25 quy tắc, gồm `ngừoi → người`, `đươc → được`, `tôii → tôi`.
- Kiểm tra cấu trúc âm tiết tiếng Việt, không cần danh sách từ, để không tự đổi từ hợp lệ.
- Enter/Tab chốt từ như dấu cách: khôi phục và tự sửa, nhưng không học và không hoàn tác.
- Tự cài lại hook khi Windows gỡ âm thầm hoặc sau sleep; nhật ký hoạt động chỉ có metadata.
- Rule ngữ cảnh trái có điều kiện, chung dữ liệu giữa native hook và Python;
  133 từ hạt giống, 8 typo/3 đích. Thiếu hoặc xung đột ngữ cảnh thì giữ nguyên.
- Từ điển hạt giống, chuẩn hóa NFC, chỉ mục deletion và edit distance có hoán
  đổi hai ký tự kề nhau; tối đa ba gợi ý.
- Rule đã xác nhận và suy luận lỗi mới có đúng một ứng viên đủ mạnh mới được
  tự sửa. Từ hợp lệ luôn được giữ; thiếu từ trong từ điển không tự động có
  nghĩa là gõ sai, và trường hợp chưa chắc chỉ có gợi ý/được giữ nguyên.
- Bảo vệ chữ hoa/tên riêng, mã có số, từ Latin chưa biết, danh sách tiếng Anh,
  email/đường dẫn và ngoại lệ cá nhân. Có công tắc tắt autocorrect.
- Tự lưu cặp autocorrect an toàn, học ngoại lệ từ hoàn tác và có bảng từ
  nghi ngờ/ngữ cảnh để người dùng duyệt cặp sửa hoặc giữ từ tường minh;
  tray, cửa sổ quản lý, demo và CLI dùng chung file UTF-8.
- Reset khi đổi ngữ cảnh, Backspace, phiên độc lập và khóa truy cập engine
  nhằm bảo vệ thư viện charset dùng trạng thái chung.
- Test harness cho tính đúng, chống sửa sai và phép đo độ trễ local.

## Build và kiểm thử

Không có bước tải mã nguồn trong lúc build: snapshot đã được ghim trong repo.
Đóng Viet Keyboard by TD trước khi build lại host, và đóng demo đang dùng DLL trước khi
ghi đè DLL. Python 3.10+ chỉ cần cho development/demo; Tkinter cần cho demo.

Trên workspace này, launcher Python và scripts build tự tìm runtime/compiler
local. Có thể dùng các lệnh:

```powershell
.\build\VietKeyboard.exe --quit | Out-String
.\scripts\python.cmd scripts/build.py
.\scripts\python.cmd scripts/build_windows.py
.\scripts\python.cmd scripts/build_tsf.py
& '.\Kiem tra.cmd'
.\scripts\python.cmd scripts/package.py
```

Trên máy phát triển, Zig nằm ở `.work\toolchain\zig-windows-x86_64-0.13.0\` trong repo (Git bỏ qua
`.work\`); cache build ở `.work\zig-build-cache`. Script tự tìm ở đó khi không đặt `ZIG_EXE`.
Khi chuyển sang máy khác, chuẩn bị Python và Zig 0.13.0, đặt đường dẫn compiler
qua `$env:ZIG_EXE = 'C:\duong-dan\zig.exe'` cho cả hai script. `build_windows.py`
tự sinh lại `native/generated_data.hpp` từ JSON; không chỉnh bảng sinh bằng tay.

```powershell
# Cách 1: Zig 0.13.0 portable, đã thử trên Windows x64.
python scripts/build.py --zig C:\duong-dan\zig.exe
# Host Windows, dùng cùng Zig qua biến ZIG_EXE nếu không có compiler local:
python scripts/build_windows.py
python scripts/build_tsf.py
.\build\VietKeyboard.exe --self-test | Out-String
python scripts/test_tsf.py
python scripts/test_personal_native.py
python scripts/test_personal_focus.py
# Thoát mọi bộ gõ và Viet Keyboard by TD đang chạy, tắt Caps Lock, không chạm phím trong khoảng 1 phút:
python scripts/test_integration.py
# Build thử khi host còn chạy và exe bị khóa:
$env:VG_HOST_OUTPUT = "$PWD\build-next\VietKeyboard.exe"; python scripts/build_windows.py
$env:VIETKB_HOST = "$PWD\build-next\VietKeyboard.exe"; python scripts/test_personal_native.py
# Cách 2 (CHƯA build được với MSVC, xem dưới): CMake 3.20+ và Visual Studio C++.
cmake -S . -B build-cmake -A x64
cmake --build build-cmake --config Release
ctest --test-dir build-cmake -C Release --output-on-failure

# Sau khi có build/viet_keyboard_engine.dll:
python scripts/verify_vendor.py
python -m unittest discover -s tests -v
python scripts/benchmark.py
```

`Kiem tra.cmd` chạy snapshot, Python, native/TSF self-test, lưu file chung
native/Python, harness focus của cửa sổ từ điển cá nhân và nhật ký hoạt động trên máy này.
Đo lại hiệu năng bằng `python scripts/benchmark.py` khi thay đổi lõi/dữ liệu.
Nếu DLL ở vị trí khác, đặt `VIETKB_ENGINE` thành đường dẫn đầy đủ.
Build thực tế dùng Zig, không phải Visual Studio. Build CMake/MSVC hiện **trượt**
(`convert.cpp`: `'mkstemp': identifier not found`, lần chạy CI đầu 12/12/2026).
CI GitHub (`.github/workflows/test.yml`, repo private `tienduc103/Viet_Keyboard_by_TD`)
tải Zig 0.13.0 có kiểm tra SHA256 rồi chạy vendor, build, Python regression,
`--self-test`, `test_tsf`, `test_activity_log` và `test_candidates`. Runner chạy
quyền admin nên host bỏ qua `VIETKB_PERSONAL_FILE`, vì vậy `test_personal_native`
chỉ chạy được trên máy thường. Các harness foreground cũng chỉ chạy được trên máy thường.

Harness Windows phải giữ cửa sổ thử foreground và không có UniKey/bộ gõ khác.
Sau test, mở lại Viet Keyboard by TD nếu muốn dùng. Benchmark không nằm trong `Kiem tra.cmd`.
Harness học từ dùng file riêng dưới `.cache`; xem PERSONAL_DICTIONARY. Có
`--wait-start` và `--start-integration` để bắt đầu sau khi giữ đúng foreground.

Harness hiện có 32 ca, gồm suy luận/lưu lỗi mới và mô phỏng phần đuôi autocomplete được bôi chọn,
correction/undo, gõ giữa dòng, ngữ cảnh, VNI, Enter/Tab, cài lại hook và reset sau di chuyển con trỏ. Để thử riêng Chrome,
mở [tests/fixtures/chrome_input.html](tests/fixtures/chrome_input.html) bằng Chrome;
thử cả thanh địa chỉ và các ô trong trang. Thanh địa chỉ Chrome đã nhận diện
(`OmniboxViewViews`/`view_1012`) có cách thay chữ riêng để tránh lặp nguyên âm
khi Chrome bôi chọn gợi ý. Không cần tắt autocomplete của trình duyệt.
Ô tìm kiếm Google/tab mới và combobox nhập văn bản được nhận khi có
TextEditPattern cùng ValuePattern xác nhận IsReadOnly=false. Dropdown chỉ
chọn, combobox readonly/mật khẩu hoặc thiếu bằng chứng vẫn được bỏ qua.
Fixture có cả input/textarea dạng combobox và các ô bảo vệ để kiểm tra lại.

`scripts/package.py` tạo `../VietKeyboard-MVP.zip`, gồm source, docs, giấy
phép, DLL và exe đã build. Git, state, Python/compiler và caches không được
đóng gói. Khi bàn giao thay đổi, cập nhật STATUS và tạo lại ZIP.

Nếu không thấy chữ tiếng Việt: kiểm tra `--status`, bật `--enable`, chọn Telex
hoặc VNI, layout English US và thoát bộ gõ khác. Chỉ các ô nhập được phân loại
an toàn mới được xử lý; dùng `Thu go Windows.cmd` để phân biệt lỗi core với
ứng dụng chưa hỗ trợ. Khi sửa sai, Backspace ngay sau correction để hoàn tác.

XArena 9.4 chạy `Arena.exe` với manifest `requireAdministrator`, nên Windows
không cho host Viet Keyboard by TD quyền thường nhận phím của nó. Khi cần gõ trong XArena,
nhấp đúp **`Mo Viet Keyboard va XArena.cmd`** và tự chấp nhận UAC để bật bộ gõ rồi
mở luôn XArena. Nếu XArena đã mở, có thể dùng `Bat bo go XArena (Admin).cmd`
để chỉ khởi động lại bộ gõ. Hai launcher dừng host hiện tại rồi mở lại đúng
binary với quyền quản trị; không bật autostart quyền cao. Đã xác minh
`tooi dduowcj ` thành `tôi được ` trong ô chat XArena.
Sau khi chơi, dùng **Ctrl+Shift+F12** hoặc menu khay để thoát host quyền cao,
rồi mở `Bat bo go Windows.cmd` nếu muốn trở lại host quyền thường. Chỉ dùng
chế độ quản trị khi cần vì hook quyền cao có phạm vi quyền lớn hơn.

## Cấu trúc repo

```text
native/                    C ABI, core C++, host Windows, bảng native sinh từ JSON
third_party/unikey/        19 tệp upstream nguyên trạng
third_party/SHA256SUMS.json kiểm tra toàn vẹn snapshot
viet_keyboard/                   engine adapter, autocorrect, session, CLI, demo
data/                      từ điển, quy tắc, ngoại lệ tiếng Anh
tests/                     regression + 1.307 fixture Telex upstream
scripts/                   build, verify, benchmark, launcher Python, build_installer.py
installer/                 script Inno Setup cho trình cài theo người dùng
docs/                      yêu cầu, bối cảnh, nguồn, kế hoạch, báo cáo kiểm thử
AGENTS.md, STATUS.md        hướng dẫn tiếp nối và tiến độ đã xác minh
LICENSE, LICENSES/         GPL-2.0-or-later và LGPL-2.0-or-later
```

## Nguồn và giấy phép

[Trang mã nguồn chính thức UniKey](https://www.unikey.org/source.html) cung cấp
engine trong x-unikey và GUI Windows cũ 3.62. Dự án sử dụng riêng core từ
[Fcitx5-UniKey](https://github.com/fcitx/fcitx5-unikey) tại commit
`ed9170c35c1a6275d105e03d7f9bc4f674c1469c`, không lấy frontend Fcitx/Qt.

Phần nguồn có GPL-2.0-or-later và LGPL-2.0-or-later theo từng tệp; phần Viet Keyboard by TD
mới dùng GPL-2.0-or-later. Giữ thông báo tác giả và cả hai văn bản giấy phép.
Khi phân phối bản build, kèm mã nguồn tương ứng, script build và giấy phép;
không đóng nguồn bản phái sinh GPL. Chi tiết kiểm tra có trong
[docs/SOURCE_REVIEW.md](docs/SOURCE_REVIEW.md).

## Kế hoạch tiếp theo

1. Mở rộng corpus đánh giá có giấy phép rõ ràng và từ điển; đo precision, false
   correction và latency. Ưu tiên giảm sửa sai trước khi tăng số lần tự sửa.
2. Kiểm thử TSF preview trong Notepad, Chromium, Office và app chat; hoàn thiện
   focus/cursor/selection, mode, UI profile và cơ chế cài đặt.
3. UI gợi ý cạnh con trỏ, đưa lựa chọn cá nhân vào TSF, cài đặt và đóng gói ký số.
4. Sau khi baseline ổn định, đánh giá mô hình ngữ cảnh local. AI là giai đoạn
   sau, không phải phụ thuộc của MVP hiện tại.

Chi tiết và tiêu chí chấp nhận nằm trong [docs/PLAN.md](docs/PLAN.md).
Bối cảnh sản phẩm được lưu ở [docs/PRODUCT_REQUIREMENTS.md](docs/PRODUCT_REQUIREMENTS.md)
và [docs/CONVERSATION_CONTEXT.md](docs/CONVERSATION_CONTEXT.md).

## Giới hạn hiện tại

Host đang dùng hàng ngày vẫn là keyboard hook/SendInput. TSF preview đã build
thành DLL nhưng chưa được cài/bật trong Win+Space và chưa có trải nghiệm Gboard
đầy đủ. Ô nhập không cung cấp metadata phù hợp được cho đi qua nguyên trạng.
Notepad++ có đường nhận diện riêng cho editor Scintilla; phạm vi đã thử là
8.9.7/UTF-8/INS, chưa đánh giá mọi encoding/plugin/phiên bản. Word đã có policy
nhận diện editor nhưng chưa có xác nhận gõ foreground trên binary cuối.
Engine Telex/VNI dùng chung; các bản sửa Zalo thay policy nhận diện ô nhập.
Nhánh TextEdit-only đã yêu cầu bằng chứng readonly rõ ràng; chưa có kiểm thử
foreground với provider TextEdit-only thật. Kết quả kiểm tra cấu trúc và TSF nằm trong
[docs/ARCHITECTURE_REVIEW.md](docs/ARCHITECTURE_REVIEW.md).
Từ điển nhỏ chưa đủ đánh giá chất lượng tiếng Việt tổng quát.
Không nhận diện hoàn hảo tiếng Anh xen tiếng Việt: trong Telex, `as` có
thể thành `á`; chọn English để nhập nguyên văn. Tên viết thường không có trong
ngoại lệ không thể được phân biệt chắc chắn với lỗi gõ. Quy tắc có thể tắt hoặc
loại trừ bằng từ điển cá nhân.

Demo Tk dựng lại đoạn nhập sau thay đổi, giới hạn 3.000 ký tự và debounce 25 ms;
host Windows xử lý từng từ bằng C++ và không phụ thuộc Python.
`--benchmark-context` đo corrector ngữ cảnh C++ sau warmup;
`scripts/benchmark.py` ghi cả số đo Python và native vào `docs/benchmark.json`.
Số đo benchmark là độ trễ lõi sau warmup, không phải latency UI hoặc gõ vào
ứng dụng khác. Hàng chờ chỉ nhận token có gợi ý từ dictionary local, không
học tần suất mọi từ đã gõ, dự đoán từ hoặc đồng bộ cloud.
