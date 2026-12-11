# Dữ liệu MVP

Từ điển và 25 quy tắc được soạn riêng cho dự án, phát hành GPL-2.0-or-later.
Trọng số là giá trị ưu tiên thủ công, không phải tần suất từ một corpus.
Đây là từ điển hạt giống nhỏ, không phải từ điển tiếng Việt đầy đủ. Danh sách
tiếng Anh chỉ là ngoại lệ minh họa; mọi từ Latin chưa biết cũng được giữ nguyên
ở lớp autocorrect, trừ typo có trong allowlist và khớp ngữ cảnh đã khai báo.
Ngoại lệ trong phiên dùng `--protect` hoặc `Corrector.protect()`. Lựa chọn
lâu dài dùng tray/manager, `VietKeyboard.exe --protect-word`, `--learn` hoặc CLI
`personal` của Python. File riêng ở `%LOCALAPPDATA%\VietKeyboard\personal.tsv` không sửa
các JSON phân phối và không vào ZIP; xem `docs/PERSONAL_DICTIONARY.md`.

`phonotactics.json` liệt kê âm đầu và vần tiếng Việt, do dự án soạn theo quy tắc chính
tả phổ thông, cùng giấy phép GPL-2.0-or-later. Python và C++ dùng chung để kiểm tra một
token có đúng cấu trúc âm tiết không; đây không phải danh sách từ có thật. Danh sách cố
ý rộng: nhận nhầm lỗi gõ là hợp lệ chỉ làm bỏ lỡ một lần sửa, còn coi từ đúng là lỗi có
thể làm hỏng văn bản. `sưa → sửa` là rule duy nhất có source là âm tiết hợp lệ, giữ theo
ví dụ người dùng yêu cầu.

Từ hợp lệ luôn được giữ nguyên. Chỉ quy tắc đã xác nhận mới tự động thay thế;
edit distance dùng để xếp hạng tối đa ba gợi ý. Không tự thêm dấu cho toàn bộ
từ không dấu. Không có corpus tải ngoài, AI, dịch vụ mạng hoặc telemetry.

`context_rules.json` phiên bản 1 chứa 3 nhóm đích (`không`, `biết`, `hiểu`),
8 cách gõ sai và 57 cặp typo/ngữ cảnh trái. Rule do dự án soạn theo yêu cầu
`tôi khoogn biết các chữ...`, cùng giấy phép GPL-2.0-or-later. Dictionary
đã thêm `mình`, `chúng`, `ta`, `chưa`, tổng 133 từ. Đây là ví dụ thủ công,
không phải corpus ngôn ngữ hay bằng chứng độ chính xác trên văn bản thực tế.

Mỗi rule có `sources` (typo NFC viết thường), `target` (từ hợp lệ) và `left`
(danh sách cụm 1–3 từ đứng ngay trước typo). Không cho khai báo từ hợp lệ
hoặc English thành source, context rỗng, target/prefix ngoài dictionary.
Nếu nhiều target cùng khớp, giữ nguyên. Python gợi ý tối đa 3 target khi thiếu
hoặc xung đột ngữ cảnh; Windows hook giữ nguyên vì chưa có popup.
Không tự thêm dấu cho mọi từ Latin, không dùng edit distance để tự sửa.

`uppercase_codes.json` liệt kê mã/viết tắt mà khi gõ toàn chữ hoa bằng Shift sẽ
trùng Telex hợp lệ (`GAS` → `GÁ`), nên được giữ nguyên. Danh sách lấy từ phép đo
trên mẫu 100 ticker và 42 viết tắt, chưa phủ toàn bộ mã niêm yết. Chỉ khớp đúng
token chữ hoa; Caps Lock hoặc có chữ thường (`GAs`) vẫn gõ ra tiếng Việt.

Sửa JSON rồi chạy `scripts/build_windows.py` và `scripts/build_tsf.py` để
đồng bộ bảng sinh. Bổ sung ca đúng và ca chống sửa nhầm vào
`tests/context_cases.json`, chạy regression/native self-test/harness và đo
lại benchmark. TSF preview hiện tắt rule ngữ cảnh tới khi vòng đời caret/
focus được kiểm thử; 24 rule một từ vẫn hoạt động như trước.
