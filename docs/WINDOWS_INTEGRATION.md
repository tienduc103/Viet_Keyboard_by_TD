# Bộ gõ Windows — Viet Keyboard by TD 0.2

Ứng dụng **VietKeyboard.exe** chạy nền, gõ Telex/VNI vào các ô nhập Windows hỗ trợ.
Đây là host ổn định dùng keyboard hook và SendInput. Repo có thêm TSF
0.3-preview; bản preview chưa được cài hoặc bật mặc định trong Win+Space.

## Dùng ngay

Thoát hoặc tắt bộ gõ khác, gồm UniKey, trước khi bật Viet Keyboard by TD. Nhấp đúp
`Bat bo go Windows.cmd`, hoặc mở **Viet Keyboard by TD** trong Start Menu sau khi
chạy `Cai bo go Windows.cmd`. Không cần Python hoặc quyền quản trị để chạy exe.

- Biểu tượng **V nền cam**: tiếng Việt đang bật; **E nền xanh lá**: English.
- **Ctrl+Shift+Space**: bật/tắt tiếng Việt.
- **Ctrl+Shift+F12**: thoát bộ gõ.
- Nhấp phải biểu tượng V/E: Telex, VNI, sửa lỗi, tự lưu cặp sửa/
  ngoại lệ, từ điển cá nhân và ô thử gõ.
- **Backspace ngay sau lần tự sửa**: khôi phục từ cũ, lưu ngoại lệ qua restart nếu học bật.
- `Thu go Windows.cmd`: mở ô thử nhận phím Windows thật, không replay bằng Tk.
- **Khởi động cùng Windows** trong menu: lựa chọn chủ động, mặc định không bật.

Gõ `tooi dduowcj gox tieengs Vieetj ` → `tôi được gõ tiếng Việt `.
VNI: `to6i d9u7o7c5 ` → `tôi được `.
`tooii ` → engine ra `tôii`, rồi sửa thành `tôi`; Backspace ngay sau Space sẽ
khôi phục `tôii `.

Giữ layout **English US** của Windows khi dùng bản này. Layout khác được cho
đi qua nguyên trạng. Các shortcut Ctrl/Alt/Windows, paste Unicode, phím di
chuyển, Enter và Tab được cho đi qua; composition được reset. Sửa tại Space và
dấu câu, chưa sửa trước Enter để tránh ảnh hưởng thao tác gửi tin nhắn.

## Phạm vi và bảo vệ

Chỉ giữ từ đang gõ, tối đa 3 từ hợp lệ vừa nhập để xét ngữ cảnh trái, và một
lần sửa gần nhất trong RAM. Không ghi log phím,
không đọc clipboard, không đọc nội dung ô nhập của ứng dụng khác, không gửi
mạng. Chỉ kiểm tra metadata accessibility: focus, loại ô nhập, password,
read-only và process. Không truy cập giá trị văn bản qua UI Automation.

Zalo PC dùng `Group` cho ô soạn tin thay vì `Edit`. Host nhận diện riêng
`Zalo.exe` + framework `Chrome` + AutomationId `richInput`. Nếu có
ValuePattern, IsReadOnly phải đọc được và bằng false. Nếu metadata xác nhận
ValuePattern không có, host chỉ nhận MSAA role Grouping với state Focused
và Focusable, không có cờ ReadOnly, Protected, Unavailable, Invisible hoặc
Offscreen. Role/state phải đọc thành công. Không cho phép mọi Group/Pane
hoặc toàn bộ cửa sổ Zalo; MSAA không ghi đè ValuePattern readonly/lỗi.
Ô mật khẩu, mất focus, readonly hay thiếu metadata vẫn đi qua nguyên trạng.

Các lời gọi UI Automation chạy ở thread riêng. Hook không chờ COM. Ô mật
khẩu Win32 hoặc ô có UIA IsPassword bị bỏ qua; ô chưa xác định, readonly,
không focus hoặc thông tin quá cũ cũng bị bỏ qua. Terminal, remote desktop
và ứng dụng chạy quyền cao hơn được bỏ qua. Nên tắt tiếng Việt khi nhập code,
tên tiếng Anh khó phân biệt hoặc dùng ứng dụng chưa được kiểm tra.

Combobox nhập văn bản, gồm ô tìm kiếm Google/tab mới, cần có cả
TextEditPattern và ValuePattern với IsReadOnly đọc thành công, bằng false.
Chrome cũng báo ValuePattern writable cho dropdown chỉ chọn, nên cờ đó
đơn lẻ chưa đủ. Không lấy text/value để nhận diện; không dùng fallback
TextEdit-only/MSAA cho combobox. Ô readonly, password hoặc thiếu metadata
được cho phím đi qua nguyên trạng.

Native host tự sửa bằng cùng bảng 24 quy tắc và từ điển của MVP. Edit distance
và ba gợi ý vẫn có trong demo Python, chưa có popup gợi ý cạnh con trỏ ở host
Windows. Tên/chữ hoa, mã và danh sách English được bảo vệ theo quy tắc bảo thủ;
không phải bộ phân loại ngôn ngữ hoàn hảo.

Host hook có thêm rule ngữ cảnh trái khai báo ở `data/context_rules.json`:
`tooi khoogn bieets cacs chuwx...` → `tôi không biết các chữ...`.
Chỉ dùng từ vừa được chính host nhập, không đọc surrounding text. Dấu câu,
focus/con trỏ/mode, Backspace, shortcut/paste và token English/lạ ngắt ngữ
cảnh. Thiếu/xung đột bằng chứng thì giữ nguyên. TSF preview tắt ngữ cảnh mới.
Chi tiết tại [CONTEXT_CORRECTION](CONTEXT_CORRECTION.md).

Đã thử trên Chrome 154.0.8037.98: thanh địa chỉ với inline autocomplete,
Telex/VNI, correction/undo và gõ giữa dòng; textarea/contenteditable local
được thử với Telex. Thanh địa chỉ native được nhận diện bằng `chrome.exe`,
framework `Chrome`, class `OmniboxViewViews`, ID `view_1012` và metadata
writable an toàn. Khi đổi dấu hoặc xóa chữ, host mở rộng vùng chọn ngược
bằng Shift+Left rồi thay suffix đang gõ, tránh Backspace chỉ xóa phần gợi ý
và để lại nguyên âm cũ. UIA vẫn chạy trên worker, không đọc giá trị/vùng chọn
văn bản; ô khác dùng cách thay chữ cũ. Không mở rộng policy cho mọi control.
Đã thử thêm ô Google tab mới và ô tìm kiếm đầu trang kết quả bằng Telex;
ô trên trang kết quả có thêm VNI/correction/undo/English. Input/textarea
local với role combobox gõ đúng; readonly/password/dropdown chỉ chọn bị
policy từ chối. Combobox dùng cách thay chữ thông thường; strategy omnibox
vẫn giới hạn ở control native nhận diện đủ.
Fixture local tại `tests/fixtures/chrome_input.html`; các ca này không chứng
minh tương thích mọi trang web hoặc browser Chromium khác.
Notepad++ 8.9.7 báo editor Scintilla là UIA Pane. Host nhận riêng process
`notepad++.exe`, HWND focus class `Scintilla` khớp NativeWindowHandle UIA,
cùng process và metadata focus/enabled/password an toàn. Worker hỏi các cờ
scalar `SCI_GETREADONLY`, `SCI_GETSELECTIONS`, `SCI_GETSELECTIONMODE` và
`SCI_GETOVERTYPE` bằng SendMessageTimeout (40ms mỗi lệnh, dừng khi lỗi),
không đọc text/value hay truyền con trỏ. Chỉ cho nhập khi writable, một vùng
chọn dạng stream và INS; unknown/readonly/OVR/nhiều con trỏ/vùng chọn cột
được bỏ qua. Các lời gọi này không chạy trong keyboard hook.

Autocomplete Scintilla phát EVENT_OBJECT_FOCUS trên mục ListBox dù editor
vẫn giữ keyboard focus. Host chỉ giữ composition với ListBox trong ListBoxX
cùng UI thread, popup thuộc đúng frame của editor mới được worker phân loại,
permit còn mới và focus/foreground không đổi. Focus khác vẫn reset. Đã thử
UTF-8/INS với autocomplete bật: Telex/VNI, correction/undo, English, ngữ cảnh,
chèn giữa dòng, reset con trỏ; readonly bị từ chối và nội dung không đổi khi
gõ thử. OVR bị policy từ chối; chưa đánh giá mọi encoding/plugin/phiên bản.
Word không công bố caret đang gõ như Edit/Document ở phần tử focus. Host chỉ
nhận riêng `WINWORD.EXE` khi HWND focus có class `_WwG`, cây UIA phía trên có
Document cùng process và TextPattern/DocumentRange trả readonly=false rõ ràng.
Màn hình Start dùng `NetUIHWND`, Protected/readonly và metadata thiếu đều bị
từ chối. Nhánh policy đã qua regression; chưa có xác nhận gõ foreground trên
binary cuối. Các ứng dụng Office khác chưa được xác minh. Xem TEST_REPORT cho
kết quả và phạm vi kiểm tra thực tế.

XArena 9.4 là ngoại lệ về quyền tiến trình: `Arena.exe` có manifest
`requireAdministrator` và chạy integrity high (RID 12288), trong khi host
thường chạy medium (RID 8192). Windows UIPI không cho hook quyền thường xử lý
phím trong process quyền cao; policy vì vậy báo `safe-window=0`, `permitted=0`.
Không nới điều kiện an toàn này. `Mo Viet Keyboard va XArena.cmd` yêu cầu UAC, dừng
host hiện tại, mở cùng binary ở high integrity rồi mở `Arena.exe`; launcher
kiểm tra cả Program Files và Program Files (x86). `Bat bo go XArena (Admin).cmd`
chỉ khởi động lại bộ gõ khi XArena đã mở. Người dùng đã xác nhận
`tooi dduowcj ` → `tôi được ` trong ô chat. Các launcher không tạo autostart
hoặc service quyền cao. Sau XArena, thoát bằng Ctrl+Shift+F12/menu khay rồi
mở lại host thường. Chế độ quản trị chỉ nên dùng khi cần vì hook chạy với
quyền lớn hơn.

Zalo PC 26.9.10: đã xác minh metadata composer được nhận diện. Zalo PC
26.10.10: người dùng gõ tay và xác nhận `tooi dduowcj ` → `tôi được ` trên
bản host đã sửa, gồm ô chat thường và ô lời nhắn trong bảng Chia sẻ.
Chưa kiểm tra trực tiếp VNI/correction/undo trong Zalo.
Công cụ giao diện gặp lỗi và Zalo crash khi đang dùng công cụ; đã dừng
kiểm thử UI tự động, không kết luận nguyên nhân crash từ sự trùng thời điểm.

Trạng thái nằm ở `%LOCALAPPDATA%\VietKeyboard`, dùng chung giữa mọi bản exe và hai mức quyền.
`windows.ini` lưu bật/tắt, phương pháp, công tắc autocorrect và công tắc nhật ký.
`personal.tsv` lưu công tắc học, cặp autocorrect đã áp dụng, token
hoàn tác/giữ nguyên và cặp sửa
tường minh; không lưu câu hoặc lịch sử phím. Worker ghi file ngoài hook và
flush khi thoát bình thường. `logs\viet_keyboard.log` là nhật ký hoạt động chỉ có metadata,
không chứa phím hay chữ đã gõ; xem README. Thư mục này nằm ngoài gói source.
Xem [PERSONAL_DICTIONARY](PERSONAL_DICTIONARY.md). Thoát ứng dụng gỡ mọi hook.

Host tự cài lại hook khi `GetLastInputInfo` cho thấy có phím hoặc chuột mà hook không
nhận được trong 3 giây, và sau khi máy thức dậy. Windows gỡ hook chậm mà không báo, nên
trước đây biểu tượng vẫn là V trong khi bộ gõ đã ngừng. Sự kiện focus từ app chạy nền
không còn reset từ đang gõ. Worker phân loại ô nhập chạy 28 lần/giây khi đang gõ và
2,5 lần/giây khi rảnh; một lần phân loại có hiệu lực tối đa 1,2 giây và mất hiệu lực
ngay khi focus đổi. Host quyền quản trị cho phép `--status`, `--quit` từ quyền thường
và tự hiện lại biểu tượng khay khi Explorer khởi động lại.

## Cài và gỡ

`Cai bo go Windows.cmd` tạo lối mở trong Start Menu của người dùng hiện tại,
trỏ tới exe trong repo. Không sao chép vào system32, không cài driver/service,
không sửa registry layout, không thay đổi bộ gõ mặc định của Windows.
Giữ nguyên thư mục dự án để shortcut hoạt động.

`Go loi tat Windows.cmd` thoát Viet Keyboard by TD và gỡ shortcut Start Menu/Startup thuộc
đúng exe này, giữ source và thiết lập. `Tat bo go Windows.cmd` chỉ thoát.
Nếu UniKey đang chạy quyền quản trị, phiên Codex có thể không đóng được nó;
dùng menu của UniKey để thoát. Ngoài launcher XArena chủ động ở trên, giữ
Viet Keyboard by TD ở quyền thường để giảm phạm vi quyền và tránh xung đột.

### TSF 0.3-preview

`VietKeyboard.TSF.dll` là text service thử nghiệm dùng cùng UniKey engine và
correction native. Nó nhận phím qua `ITfKeyEventSink`, thay vùng chữ qua
`ITfEditSession` và giữ vùng đang gõ bằng TSF composition. Vì thế mỗi ứng dụng
không cần một cách nhập riêng nếu ứng dụng tuân thủ TSF; editor đặc biệt vẫn
cần kiểm thử và có thể cần fallback có giới hạn.

Build bằng `scripts/build_tsf.py`, smoke test bằng `scripts/test_tsf.py`.
`Cai bo go TSF thu nghiem.cmd` hiện hộp UAC, chép DLL vào `%ProgramFiles%\VietKeyboard` rồi đăng ký COM/profile từ đó (`scripts/tsf_register.ps1`). Không đăng ký từ `build\`: mọi tiến trình dùng TSF, kể cả tiến trình admin, đều nạp DLL này, nên đường dẫn phải chỉ admin ghi được;
`Go bo go TSF thu nghiem.cmd` gỡ đăng ký. Đăng ký không tự chọn profile làm
bộ gõ hiện hành. Preview hiện chỉ có Telex, chưa có language-bar UI, VNI,
per-app mode, chữ ký số hoặc kiểm thử gõ thật trên Office/Chromium/Notepad++.
Không chạy đồng thời TSF preview với hook host hoặc UniKey khi kiểm thử.

## Phát triển

```powershell
# Chạy từ thư mục repo, Zig 0.13.0 portable.
python scripts/build_windows.py
python scripts/build_tsf.py
build\VietKeyboard.exe --self-test
python scripts/test_tsf.py
build\VietKeyboard.exe --benchmark-context
# Integration test chỉ gửi/đọc fixture trong các Edit do chính exe tạo.
# Thoát mọi bộ gõ khác; cửa sổ test phải được foreground.
build\VietKeyboard.exe --integration-test
build\VietKeyboard.exe --status
build\VietKeyboard.exe --inspect-focus
build\VietKeyboard.exe --telex
build\VietKeyboard.exe --vni
build\VietKeyboard.exe --enable
build\VietKeyboard.exe --disable
build\VietKeyboard.exe --quit
```

Đóng bộ gõ trước khi build lại exe đang chạy. `generate_native_data.py` đồng
bộ bảng native từ JSON; không sửa `generated_data.hpp` bằng tay. Core thuần và
host tách ở `native/windows_core.hpp` và `native/windows_host.cpp`.

Các ca native gồm 1.307 fixture upstream, quy tắc, NFC, Unicode delta, bảo vệ,
Backspace, chữ đầu viết hoa và corpus ngữ cảnh chung với Python. Integration
test có 26 ca: Telex/VNI, correction/undo, ticker/English, mode tắt/password/
focus, inline autocomplete, gõ giữa dòng và reset ngữ cảnh sau di chuyển.

`--inspect-focus` phục vụ chẩn đoán metadata khi cửa sổ cần kiểm tra đang
foreground. Lệnh in cờ phân loại, role/state và ID control ASCII đã lọc;
không đọc nội dung, tên liên hệ, giá trị ô nhập hay clipboard. Cờ `readonly`
trong output thuộc ValuePattern; khi pattern không có, xem metadata legacy
và kết luận `permitted`. `permitted=1` xác nhận policy nhận diện ô nhập,
không thay thế phép thử gõ thực tế. Các cờ `scintilla-*` ghi nhận metadata
native của Notepad++; `host-policy` là bitmask permit đang chạy: 1=allowed,
2=fresh, 4=epoch khớp, 8=foreground khớp, 16=HWND focus khớp. Giá trị 31 là
đủ điều kiện tại thời điểm chẩn đoán, không thay kết quả gõ. Từ Codex, lệnh/harness tương tác desktop
cần chạy ngoài desktop cô lập của sandbox; `--status` trong desktop cô lập
có thể báo `not-running` dù host trên desktop người dùng vẫn chạy.

## Nền tảng kỹ thuật

[LowLevelKeyboardProc](https://learn.microsoft.com/en-us/windows/win32/winmsg/lowlevelkeyboardproc)
cần hoàn tất nhanh; các lời gọi cross-process được đưa khỏi hook.
[SendInput](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendinput)
bị giới hạn bởi UIPI, nên host bỏ qua process có integrity cao hơn và tắt nếu
Windows không nhận đầy đủ batch thay thế. Input do host phát sinh có tag riêng
để tránh vòng lặp. [ToUnicodeEx](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-tounicodeex)
được gọi với cờ không thay đổi dead-key state.

Nhánh Chia sẻ chỉ đọc role/state qua
[LegacyIAccessible](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-implementinglegacyiaccessible),
kiểm tra [MSAA state constants](https://learn.microsoft.com/en-us/windows/win32/winauto/object-state-constants)
trên worker. Không gọi Value/Name/Text hoặc SetValue của control khác.

[Chromium UIA provider](https://chromium.googlesource.com/chromium/src/+/refs/heads/main/ui/accessibility/platform/ax_platform_node_win.cc)
cấp TextEditPattern cho text field/document/text, còn ValuePattern có thể
xuất hiện ở control khác. Policy combobox kết hợp
bằng chứng sửa văn bản với readonly, thay vì suy từ loại control đơn lẻ.

## Tiếp theo

Tham chiếu Scintilla: [API readonly và selection](https://www.scintilla.org/ScintillaDoc.html),
[message constants của Notepad++](https://github.com/notepad-plus-plus/notepad-plus-plus/blob/master/scintilla/include/Scintilla.h)
và [cấu trúc ListBoxX](https://github.com/notepad-plus-plus/notepad-plus-plus/blob/master/scintilla/win32/ListBox.cxx).

Đăng ký TSF preview trên phiên kiểm thử có quyền quản trị, kiểm tra vòng đời
composition trong Notepad, Chromium, Office, Zalo và Notepad++, rồi bổ sung
mode/UI và installer. Bản hook hiện tại vẫn là bản dùng thử ổn định hơn;
chưa có tuyên bố tương thích mọi ứng dụng Windows.
