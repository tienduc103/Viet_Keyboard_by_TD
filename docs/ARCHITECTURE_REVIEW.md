# Rà soát cấu trúc và nguyên lý nhập Windows

Ngày **06/10/2026 (Asia/Saigon)**. Tài liệu gồm rà soát baseline và phần
cập nhật sau khi triển khai lát cắt TSF 0.3-preview.

## Kết luận

Cấu trúc engine → composition → correction → xuất chữ hợp lý cho MVP.
Engine Telex/VNI dùng chung cho các ứng dụng. Lớp tích hợp Windows hiện là
hook/SendInput có kiểm tra accessibility, còn hạn chế để dùng rộng rãi.
Nhánh TextEdit đã được siết readonly; TSF preview đã có composition và edit
session thật. TSF chưa thay host đang dùng cho tới khi qua ma trận ứng dụng.

Không phải mỗi phần mềm cần một thuật toán gõ khác. Với host hiện tại, các
ô nhập có metadata chuẩn dùng cùng đường xử lý; một số editor đặc biệt cần
adapter nhận diện riêng. Sửa Zalo là sửa điều kiện nhận diện ô nhập, không
sửa cách biến `tooi` thành `tôi`. Nếu tiếp tục thêm tên app/ID control cho
mọi lỗi tương thích, chi phí bảo trì tăng theo app và phiên bản giao diện.

## Luồng hiện tại đã đối chiếu với source

```text
Phím vật lý
  → keyboard hook kiểm tra mode, shortcut, focus, layout English US
  → kiểm tra permit từ worker UIA và policy
  → UniKey engine trong Composition tạo từ Unicode
  → khi gặp dấu phân cách: correction bằng rule đã xác nhận
  → tính đoạn khác nhau với từ host đang giữ trong RAM
  → SendInput phát Backspace và Unicode vào ứng dụng
```

Worker UIA chạy riêng, đọc metadata focus/password/enabled/readonly/process;
chạy lại sau mỗi lượt xử lý và khoảng nghỉ 35 ms. Hook chỉ chấp nhận permit
khớp foreground, HWND focus, epoch và tuổi công bố dưới 200 ms. Metadata
không rõ, mất permit hoặc layout không phù hợp thì reset và cho phím đi qua.

Các thành phần:

| Tệp | Vai trò thực tế |
|---|---|
| `third_party/unikey/` | Engine/charset dùng chung, snapshot upstream |
| `native/windows_core.hpp:58` | Engine C++ gọi UniKey trực tiếp |
| `native/windows_core.hpp:100` | Correction native bằng rule, dictionary và ngoại lệ |
| `native/windows_core.hpp:117` | Từ đang gõ và một lần correction có thể hoàn tác |
| `native/input_policy.hpp:21` | Quyết định ô nhập có được xử lý |
| `native/windows_host.cpp:248` | Worker phân loại metadata, nằm ngoài hook |
| `native/windows_host.cpp:315` | Phát Backspace/Unicode qua SendInput |
| `native/bridge.cpp`, `viet_keyboard/` | DLL/wrapper và demo Python riêng |

Host exe link trực tiếp source UniKey, không chạy Python và không gọi DLL
adapter của demo. Từ `Composition` trong C++ hiện là buffer nội bộ; chưa
phải vùng composition mà Windows và ứng dụng cùng quản lý qua TSF.

## Vì sao hai ô Zalo cần sửa riêng?

| Ô nhập | Cách host hiện xử lý | Bằng chứng |
|---|---|---|
| Edit/Document có ValuePattern writable | Nhánh dùng chung, không xét tên app | Source policy; harness Edit và Chrome ở phiên trước |
| Edit/Document chỉ có TextEdit | Chỉ chấp nhận khi TextRange báo readonly=false rõ ràng | Regression native |
| Zalo chat `richInput` | Group/Chrome/Zalo.exe + ValuePattern writable | Metadata và người dùng xác nhận ở phiên trước |
| Zalo lời nhắn Chia sẻ `richInput` | Cùng component, thiếu ValuePattern; dùng role/state MSAA | Metadata và người dùng xác nhận ở phiên trước |
| Notepad++ | Lúc rà soát: Pane bị bỏ qua. Phiên sau nhận diện riêng HWND Scintilla/writable/single stream/INS và giữ focus autocomplete có giới hạn | 8.9.7/UTF-8 đã thử; xem TEST_REPORT phiên sửa Notepad++ |
| Word | Policy editor riêng đã thêm: WINWORD/_WwG/ancestor Document/TextPattern writable | Regression pass; chưa có xác nhận gõ foreground trên binary cuối |
| Office khác | Chưa xác minh | Không suy từ Word/harness/Chrome/Zalo |

UIA là giao diện accessibility. Control type và pattern được công bố tùy
control; chúng không tạo thành một giao thức nhập văn bản thống nhất cho
mọi editor. Bảng [control types/patterns của Microsoft](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-controlpatternmapping)
cho thấy Document, Edit và Group có các yêu cầu pattern khác nhau.

## Các điểm đúng và nên giữ

- Tách engine/correction khỏi nhận diện app và xuất phím; engine và dữ liệu
  không cần đổi khi bổ sung một loại ô nhập.
- COM/UIA cross-process ở worker, không chờ provider trong callback hook.
  Nhánh nhập bình thường không đọc Value/Name/Text/clipboard để thu thập dữ liệu.
- Có tag riêng cho phím do host phát sinh, reset khi đổi focus/mode,
  shortcut, phím điều hướng và thao tác chuột đã nhận diện.
- Xóa theo `wstring` của từ đang gõ, không dùng số byte UTF-8. Miền đầu vào
  engine hiện là phím ASCII và chữ tiếng Việt; đây chưa phải xử lý grapheme
  tổng quát cho emoji/chuỗi Unicode tùy ý trong editor.
- Bỏ qua process quyền cao hơn, ô mật khẩu đã nhận diện và ô unknown.
  [SendInput bị giới hạn bởi UIPI](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendinput).
- Tự sửa bảo thủ theo rule, có tắt/undo; ranking/gợi ý Python chưa được
  đưa vào native host. Không cần AI để thực hiện Telex/VNI.

## Phát hiện cần xử lý

### 1. Ưu tiên cao: TextEdit-only chưa có bằng chứng readonly

`input_policy.hpp:35` trả `standardTextControl && textEditPattern` khi
ValuePattern không có. `inputMetadata()` chỉ kiểm tra pattern available ở
nhánh này; không lấy thuộc tính IsReadOnly của TextRange. Vì vậy policy có
thể cho phép nhập khi readonly chưa xác định. Đây là khoảng thiếu trong
bảo vệ readonly, dù nhánh ValuePattern và MSAA Zalo đã có kiểm tra riêng.

Probe C++ biên dịch với header thật, các cờ `known`, `focused`, `enabled`,
`sameProcess`, `standardTextControl`, `textEditPattern` đều true;
`password=false`, `valuePattern=false`:

```text
TextEdit-only, readonly unknown: permitted=1
TextEdit-only, readonly true: permitted=1
TextEdit-only, readonly false: permitted=1
ValuePattern, readonly true: permitted=0
```

Dòng readonly true là kiểm tra logic policy khi được cung cấp cờ đó; collector
hiện chưa thu cờ readonly riêng cho TextEdit-only. Chưa tái hiện trên control
readonly của ứng dụng khác và chưa ghi nội dung vào ô như vậy. Baseline hiện
chưa bao phủ trường hợp này nên vẫn pass.

Hướng sửa: worker phải có bằng chứng writable riêng cho nhánh này, chẳng hạn
metadata [IsReadOnly của TextRange](https://learn.microsoft.com/en-us/windows/win32/winauto/uiauto-textattribute-ids)
với giá trị bool rõ ràng; thiếu/mixed/lỗi thì reject. Chỉ sự hiện diện của
[TextEdit](https://learn.microsoft.com/en-us/windows/win32/winauto/textedit-control-pattern)
không phải phép kiểm tra readonly. Không mở rộng Group/Pane theo tên chung.

### 2. Giới hạn kiến trúc: SendInput không xác nhận văn bản đã được áp dụng

`replace()` tính delta từ buffer nội bộ, chỉ kiểm tra lại foreground ngay
trước batch. Nó không xác nhận lại focus/epoch/selection trong hàm này,
không có document lock và không nhận kết quả từ editor rằng chữ đã được
chèn/xóa đúng. Trả đủ số event của SendInput chỉ xác nhận đưa vào input
stream, không xác nhận nội dung editor. Nếu ứng dụng tự sửa chữ, đổi con trỏ
hoặc focus trong cùng cửa sổ, buffer có thể lệch với chữ thực tế.

Hook đã kiểm tra focus/epoch trước khi xử lý; mouse/shortcut/navigation có
reset, nên đã giảm rủi ro. Tuy vậy, chưa theo dõi caret/selection/document
theo giao thức của ứng dụng. Đây là giới hạn và rủi ro đọc từ source, chưa
phải ca xóa nhầm đã tái hiện trong phiên rà soát. Siết kiểm tra trước batch
có ích nhưng không thay thế composition và edit session thật.

### 3. Độ phủ và đồng bộ hai host còn thiếu

- Permit bất đồng bộ có thể chưa sẵn sàng lúc vừa đổi ô nhập. Các phím đó
  được cho đi qua và reset; host không dựng lại phần đã gõ trước đó. Vì vậy
  test core pass không chứng minh trải nghiệm gõ ngay sau focus ổn ở mọi app.
- Harness 8 ca dùng Edit do exe sở hữu; `eligible()` có đường trực tiếp cho
  Edit này, nên không kiểm tra worker UIA cross-process ở mỗi ca. Chrome/Zalo
  là bằng chứng bổ sung hữu hạn, không thay cho ma trận ứng dụng.
- Demo Python và native Composition có khác thứ tự correction/UniKey restore
  ở boundary: CLI `compose 'tooii '` hiện cho `tooii `; native harness ở
  phiên trước cho `tôi ` và undo thành `tôii `. Nên có corpus parity chung
  trước khi chia sẻ thêm backend; không coi demo là bản sao đầy đủ của host.

## Hướng kiến trúc tiếp theo

Giữ UniKey engine, dữ liệu và correction native. Thêm host **TSF Text Input
Processor** làm đường chính; tray/settings ở tiến trình riêng khi cần.

```text
Ứng dụng hỗ trợ TSF ↔ Windows TSF ↔ host TSF ↔ UniKey + correction native
Ứng dụng cần fallback ↔ host hook có policy riêng ↔ cùng engine/correction
```

Microsoft mô tả [TSF](https://learn.microsoft.com/en-us/windows/win32/tsf/what-is-text-services-framework)
là giao diện để text service và ứng dụng hỗ trợ TSF trao đổi input mà không
cần biết chi tiết của nhau. [Composition](https://learn.microsoft.com/en-us/windows/win32/tsf/compositions)
quản lý vùng chữ đang nhập; [edit session](https://learn.microsoft.com/en-us/windows/win32/tsf/edit-sessions)
xin quyền đọc/ghi với document lock. Từ đó, tôi đề xuất TSF để giảm phụ thuộc
ID UIA và thao tác Backspace. TSF preview bên dưới hiện thực quyết định này;
chưa có bằng chứng để bảo đảm mọi editor đều tương thích.

Thứ tự thực hiện đề xuất:

1. Siết TextEdit-only readonly, thêm regression và kiểm thử foreground/provider.
2. Chuẩn hóa contract engine/correction theo phiên và corpus parity Python/native;
   tách logic tạo từ khỏi cách xuất chữ. TSF DLL có thể có nhiều phiên trong
   một process; giữ serialization cho charset UniKey có trạng thái dùng chung.
3. Dựng TSF activation/profile, key handling, edit session, composition,
   focus/selection và input scope; chỉ thao tác vùng đang nhập được cấp quyền.
   Không tự thêm đọc văn bản quanh con trỏ để thu thập ngữ cảnh.
4. Test theo loại editor/framework và các app đại diện, gồm gõ ngay sau đổi
   focus, selection, di chuyển con trỏ, paste, undo, password/readonly và
   32/64 bit. Kiểm thử mỗi app vẫn cần, thuật toán Telex/VNI vẫn dùng chung.
5. Giữ fallback có giới hạn và có test khi cần; không bật cả hai backend
   cùng xử lý một phím. Adapter theo app chỉ dành cho ngoại lệ đã xác minh.

TSF là hướng phù hợp cho mục tiêu bộ gõ Windows dùng rộng rãi. Không cần
viết lại toàn dự án; phần cần phát triển lớn là host tích hợp hệ điều hành.

## Xác minh trong phiên này

- Vendor verification: 19 tệp pass; Python: 24 tests pass, gồm 1.307 fixture.
- Native self-test: 1.543 checks pass; hash exe/DLL khớp `docs/build.json`.
- Probe policy: 4 kết quả ở trên, biên dịch Zig 0.13.0, chạy local; mã/exe
  probe ở `.cache/architecture-review`, không đưa vào gói phân phối.
- CLI Telex: `tooi dduowcj ` → `tôi được `; parity sample `tooii ` → `tooii `.
- Desktop thật lúc **10:06:59**: host `running enabled telex autocorrect
  hook-ready`, shortcut tồn tại/target đúng, autostart tắt, không thấy UniKey.
- Không chạy lại foreground harness hoặc gõ vào Zalo/Office/Chrome trong
  phiên này. Không build lại host/DLL; không thay hash hay benchmark.

Lệnh và phạm vi bằng chứng được bổ sung trong `TEST_REPORT.md`; tiến độ trong
`STATUS.md`. Phiên này bàn giao kết quả rà soát và tài liệu, chưa sửa các
phát hiện hoặc triển khai TSF.

## Cập nhật triển khai TSF 0.3-preview — 06/10/2026

- Thêm `native/tsf_service.cpp`: COM text service, profile, key-event sink,
  thread focus, edit session bất đồng bộ và TSF composition. Mỗi context có
  `Composition` dùng lại UniKey/correction native; gọi engine được khóa vì
  charset upstream có trạng thái dùng chung.
- Thêm `VietKeyboard.TSF.dll`, build/smoke test và hàm đăng ký/gỡ profile. Profile
  đăng ký ở trạng thái chưa bật mặc định; launcher cần UAC vì COM registration
  nằm ở HKLM. Bản preview không tự đổi bộ gõ hiện hành.
- Nhánh hook vẫn tồn tại làm bản dùng thử/fallback. Hai backend không được bật
  đồng thời khi kiểm thử.
- Sửa phát hiện TextEdit-only: worker lấy `UIA_IsReadOnlyAttributeId`; policy
  reject khi thuộc tính thiếu, mixed hoặc true. Native self-test tăng lên
  1.545 checks.
- Đã build Zig x64 và smoke test TSF 8 checks. Chưa hoàn tất registration
  roundtrip có UAC và chưa gõ thật qua profile trong Notepad/Office/Chromium,
  nên TSF vẫn là preview, chưa là đường chạy mặc định.
