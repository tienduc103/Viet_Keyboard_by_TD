# Học và lưu từ cá nhân local

Triển khai ngày 06/10/2026 theo yêu cầu “thêm tính năng học, lưu từ lâu dài”.
Áp dụng cho host Windows hook và demo/CLI Python; TSF preview chưa nạp từ
điển cá nhân. Không cần AI, API key hoặc Python để dùng host Windows.

## Cách dùng

Nhấp phải biểu tượng V/E, chọn **Từ điển cá nhân...**. Nhập một từ Unicode
ở ô trái và từ đúng ở ô phải, bấm **Lưu cặp sửa**. Ví dụ `bizt → biết` là
cặp do bạn chủ động khai báo. **Không tự sửa từ này** giữ nguyên từ ở ô trái;
**Xóa mục chọn** bỏ lựa chọn đang chọn và trả về hành vi correction mặc định.
Mỗi từ chỉ có một lựa chọn: giữ nguyên hoặc cặp sửa. Giữ nguyên thay thế cặp
sửa cùng nguồn; lưu lại cặp sửa thay thế lựa chọn giữ nguyên.

Phần **Bảng từ nghi ngờ** hiển thị `Từ gõ`, `Gợi ý` và `Ngữ cảnh trái`.
Corrector chỉ thêm hàng khi giữ nguyên một token nhưng có gợi ý dictionary
local; đây không phải autocorrect. Chọn hàng để điền sẵn hai ô, sửa target
nếu cần rồi bấm **Cho phép học cặp này**. Phê duyệt/giữ nguyên sẽ xóa hàng
chờ tương ứng. **Bỏ khỏi hàng chờ** chuyển đúng cặp `source → suggestion`
sang danh sách **Đã loại khỏi hàng chờ**, được lưu qua restart và không được
gợi ý lại. Chọn cặp trong danh sách này rồi bấm **Gợi ý lại** để xóa quyết
định loại bỏ; cặp có thể xuất hiện lại khi gặp token đó lần sau.
Sau khi phê duyệt hoặc giữ nguyên, cửa sổ native chọn dòng nghi ngờ kế tiếp,
nạp lại hai ô và trả focus về bảng. Sau khi xóa lựa chọn đã học, nó chọn dòng
kế tiếp hoặc dòng trước nếu vừa xóa dòng cuối rồi trả focus về danh sách.
Mỗi source giữ một hàng mới nhất. Không có giới hạn riêng theo số hàng;
giới hạn dung lượng file an toàn hiện có vẫn áp dụng cho toàn bộ personal store.

**Tự lưu cặp sửa và ngoại lệ** mặc định bật. Sau khi autocorrect
thực sự thay một token bằng rule an toàn không phụ thuộc ngữ cảnh, host/Python
lưu đúng `token trước → token sau`. Ví dụ `tôii → tôi`. Việc này không
quét lịch sử gõ, không suy đoán từ câu và không lưu thao tác Telex/VNI thô.
Rule chỉ đúng nhờ ngữ cảnh trái không được biến thành cặp cá nhân vô
điều kiện.

Từ ngày 07/10/2026, khi học bật, corrector có thể tìm target cho lỗi mới bằng
từ điển local và dạng Telex chuẩn. Nó chỉ áp dụng khi từ đích đủ phổ biến,
khoảng cách sửa nhỏ, có bằng chứng Telex/dấu mạnh và chỉ có một ứng viên tốt
nhất. Vì vậy `neesuu → nếu`, `looixi → lỗi`, `suwa → sửa` được sửa ở
lần đầu và cặp thực tế được lưu. English/tên/code/từ hợp lệ vẫn được bảo vệ;
trường hợp mơ hồ giữ nguyên. Tắt học cũng tắt suy luận mới nhưng không vô hiệu
các rule/cặp đã xác nhận. Host không đọc lại document để quan sát người dùng
sửa sau đó.

Từ ngày 05/11/2026, suy luận và hàng chờ đều dựa trên cấu trúc âm tiết (âm đầu, vần,
dấu; `data/phonotactics.json`, không dùng danh sách từ). Bản trước coi mọi từ ngoài
133 từ hạt giống là đáng ngờ nên đổi `cô → có`, `cửa → của`, `mời → mới`, `đừng → đúng`,
`nam → năm` rồi còn tự lưu thành luật; đo trên 813 từ đúng chính tả có 85 từ bị đổi và
78% bị đưa vào hàng chờ. Quy tắc hiện tại:

- Token đúng cấu trúc âm tiết không bị suy luận sửa. Ngoại lệ có chủ đích duy nhất là rule
  `sưa → sửa` (ví dụ người dùng yêu cầu), đánh đổi là `say sưa` cần Backspace một lần.
- Từ ASCII: dưới 4 chữ cái không suy luận. Một chữ cái bị thay thế không còn là bằng
  chứng (`tool`/`tooi`, `hook`/`hoom`); chỉ thêm, bớt hoặc đảo chữ mới là lỗi gõ.
- Hàng chờ chỉ nhận token sai cấu trúc từ 3 chữ cái (bỏ `đc`, `đt`) và từ ASCII có bằng
  chứng: đúng là từ thường gặp bị thiếu dấu (`khong`, `biet`) hoặc gần phím Telex và
  cùng bộ chữ cái, sai lệch tối đa một chữ, không tính phím bổ trợ (`nafyu`, `chwua`).
- Cặp do người dùng duyệt vẫn được áp dụng kể cả khi source là từ hợp lệ.

Backspace ngay sau một lần tự sửa khôi phục token Unicode trước autocorrect
và thay cặp vừa lưu bằng lựa chọn không sửa token đó nữa, kể cả sau
restart. Ví dụ phím Telex `tooii ` → `tôii ` → `tôi `; Backspace khôi phục
`tôii `, xóa cặp `tôii → tôi` và lưu ngoại lệ `tôii`.

Tắt công tắc học sẽ dừng cả tự lưu cặp mới lẫn lưu hoàn tác mới.
Ngoại lệ trong RAM của lần hoàn tác vẫn có hiệu lực trong phiên; những lựa
chọn đã lưu vẫn áp dụng. Muốn bỏ một mục, dùng **Xóa mục chọn**.

## File lưu và phạm vi dữ liệu

File mặc định là **`%LOCALAPPDATA%\VietKeyboard\personal.tsv`**, dùng chung giữa mọi bản exe
và cả hai mức quyền; trước đây mỗi bản exe có một `state/` riêng nên dữ liệu bị lệch nhau.
Lần chạy đầu tự nhập từ `%LOCALAPPDATA%\VietGPT` (thư mục của tên cũ VietGPT; chỉ khi không đặt
`VIETKB_STATE_DIR`), nếu không có thì từ `state/` cạnh exe, kiểm toán rồi tạo file mới; file cũ giữ nguyên.
File ghi trước khi đổi tên (dòng đầu `VietGPT-Personal\t1` hoặc `VietGPT-Personal-DPAPI\t1`) vẫn đọc được
và được lưu lại với tên mới; entropy DPAPI giữ nguyên chuỗi cũ để giải mã được. `windows.ini` cũ có mục
`[VietGPT]` vẫn được đọc; lần lưu sau ghi vào `[VietKeyboard]`.
`VIETKB_STATE_DIR` đổi cả thư mục, `VIETKB_PERSONAL_FILE` chỉ đổi file này.
Host tạo file khi chạy; Python tạo khi có lựa chọn cần lưu. UTF-8, văn bản
thuần, tối đa 1.024 mục và 128 KiB; mỗi từ 1–32 chữ cái Unicode BMP, chuẩn
hóa NFC, không có khoảng trắng/số/ký hiệu. Source và từ giữ nguyên dùng
chữ thường; target giữ cách viết hoa do người dùng nhập.

Chỉ lưu công tắc học, cặp token của autocorrect đã áp dụng, token đã
hoàn tác/chủ động giữ nguyên, cặp từ do bạn nhập và hàng chờ gồm source,
gợi ý, tối đa 3 token ngữ cảnh trái do chính host vừa gõ. Không lưu toàn câu,
lịch sử phím, thời điểm, tên ứng dụng, văn bản bên phải, nội dung đã có sẵn,
UIA value hoặc clipboard; không gửi mạng. Ngữ cảnh dùng để tự sửa theo rule
vẫn ở RAM; chỉ bản sao giới hạn đi kèm hàng chờ được lưu. File cá nhân có thể chứa tên/thuật ngữ riêng; bạn có thể tự
copy file để sao lưu. File nằm ngoài repo nên không vào ZIP phân phối và di chuyển
repo không ảnh hưởng. `--merge-personal FILE` gộp một bản sao khác, có file `.bak-`
kèm thời điểm; đồng bộ/export riêng chưa triển khai.

Hàng chờ không có giới hạn riêng theo số hàng, nhưng ngừng thêm khi file còn dưới
16 KiB trước giới hạn dung lượng để cặp sửa và ngoại lệ thật vẫn lưu được.
Thao tác không đổi dữ liệu không ghi lại file, tránh ghi đĩa mỗi lần gõ lại một từ.

`--audit-learned` liệt kê cặp có source là từ hợp lệ hoặc English; thêm `--apply` để
chuyển chúng về hàng chờ (cặp đã loại thì bỏ) và xóa hàng chờ mà quy tắc hiện tại sẽ
không tạo. Ngoại lệ, cặp lỗi gõ thật và danh sách đã loại được giữ. Lần đầu nâng cấp
đã tự làm việc này. Chỉ chạy `--apply` lại sau khi đã duyệt xong hàng chờ, vì các cặp
vừa chuyển về hàng chờ chưa duyệt sẽ bị xóa như hàng nhiễu ở lần chạy sau.

Ví dụ định dạng (ký hiệu phân tách thật là tab):

```text
VietKeyboard-Personal	1
learning	1
protect	tôii
replace	bizt	biết
review	nguoif	người	tôi muốn
dismiss	chaof	cần
```

Chữ hoa/tên riêng, cấu trúc code/email/URL, English và từ hợp lệ trong từ
điển vẫn được ưu tiên giữ nguyên. Cặp cá nhân có ưu tiên hơn rule typo mặc
định sau các bảo vệ đó. Target do người dùng khai báo được xem là từ riêng,
kể cả chưa có trong dictionary hạt giống. Không mở rộng policy ô nhập hay
cho phép hook xử lý mật khẩu/readonly/unknown/elevated.

## Ghi file và lỗi

Hook chỉ dùng snapshot RAM và xếp cặp/ngoại lệ vào hàng đợi trên thread của nó.
Message handler chuyển công việc sang worker; mọi đọc/ghi/lock file chạy
ngoài callback keyboard hook. Worker khóa một byte ở `personal.tsv.lock`,
nạp bản mới nhất để gộp lựa chọn giữa native/Python, ghi file tạm, flush và
thay file nguyên tử. Thoát bình thường chờ worker hoàn tất lựa chọn đang chờ.

Native kiểm tra thay đổi file mỗi 2 giây trên worker; CLI cũng thông báo nạp
lại cho host đang chạy. Python CLI đọc lúc khởi tạo, demo đọc lúc mở và gộp
bản mới nhất mỗi lần lưu. Demo đang mở chưa tự cập nhật snapshot khi một
process khác sửa file; mở lại demo để nạp lựa chọn đó.

File sai định dạng/phiên bản, quá giới hạn, không có quyền ghi, lỗi thay file
hoặc lock quá 1 giây được báo là chưa lưu/nạp được. Giữ file cũ, không tự ghi
đè file hỏng. Native hiển thị lỗi qua thông báo và cửa sổ quản lý; ngoại lệ
undo có thể chỉ còn trong RAM khi lưu thất bại. Hàng đợi giới hạn 64 lựa chọn;
nếu đầy, trạng thái quản lý báo lựa chọn chưa được lưu. Sau lỗi cần sửa quyền/
định dạng hoặc giải phóng dung lượng, rồi lưu lại lựa chọn.

## CLI và kiểm thử

Chạy từ thư mục dự án:

```powershell
.\build\VietKeyboard.exe --personal-dictionary | Out-String
.\build\VietKeyboard.exe --learn "bizt" "biết" | Out-String
.\build\VietKeyboard.exe --protect-word "tôii" | Out-String
.\build\VietKeyboard.exe --list-learned | Out-String
.\build\VietKeyboard.exe --forget-word "bizt" | Out-String
.\build\VietKeyboard.exe --learning-off | Out-String
.\build\VietKeyboard.exe --learning-on | Out-String

.\scripts\python.cmd -m viet_keyboard personal learn "bizt" "biết"
.\scripts\python.cmd -m viet_keyboard personal protect "tôii"
.\scripts\python.cmd -m viet_keyboard personal list
.\scripts\python.cmd -m viet_keyboard personal forget "bizt"
.\scripts\python.cmd -m viet_keyboard personal learning off
```

CLI quản lý file dùng được khi host không chạy. `--status` thêm `learning-on`
hoặc `learning-off`. `VIETKB_PERSONAL_FILE` chọn file khác cho các process
được khởi chạy với biến môi trường đó; không đổi file của host đã chạy.

`Kiem tra.cmd` gồm 17 tests Python về personal store, script native/Python
kiểm tra lưu chung và harness focus manager. Chúng kiểm tra restart,
concurrent merge, toggle, lỗi ghi, file hỏng và điều hướng sau thao tác; dùng
fixture riêng trong `.cache`, không ghi vào state thật. `scripts/smoke_demo.py`
thử cả callback lưu cặp/giữ từ và đường dẫn trong cửa sổ quản lý Tk ẩn.

Harness foreground thường `--integration-test` không đọc/ghi từ điển cá nhân.
Harness riêng `--integration-test-learning` chỉ chấp nhận biến môi trường
trỏ đến file dưới repo `.cache`; chạy hai process nối tiếp trên cùng file:
lần đầu xác nhận tự suy luận/lưu ba lỗi mới, tự lưu cặp, hoàn tác đổi thành ngoại lệ và tắt học;
lần sau xác nhận lựa chọn còn sau restart. Có
thể thêm `--wait-start`, đưa cửa sổ thử lên foreground rồi gọi
`--start-integration`. Thoát bộ gõ khác trước khi chạy; mất foreground không
được tính pass. Bằng chứng thực tế tại TEST_REPORT/STATUS.
