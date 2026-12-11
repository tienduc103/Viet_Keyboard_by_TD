# Sửa lỗi theo ngữ cảnh trái — bước đầu

Ngày 06/10/2026 (Asia/Saigon). Áp dụng trong host Windows hook và demo/CLI
Python. Engine vẫn là UniKey thật; toàn bộ chạy local, không AI/API key.

## Hành vi

Khi gõ `tooi khoogn bieets cacs chuwx...`, kết quả là
`tôi không biết các chữ...`. `khoogn` đứng riêng, hoặc sau `mã`, `hello`, dấu
ngắt câu, vẫn giữ nguyên. Trong Telex, trước Space engine có thể hiện `khôgn`;
chỉ sửa thành `không` tại ranh giới từ khi ngữ cảnh phù hợp.

Rule hiện có 3 nhóm đích, 8 typo và 57 cặp typo/prefix:

| Typo | Đích | Ví dụ ngữ cảnh trái |
|---|---|---|
| `khoogn`, `khoongn`, `khôgn` | không | `tôi`, `bạn`, `chúng ta`, `chúng tôi` |
| `biêt`, `biets`, `biét` | biết | `tôi`, `không`, `chưa`, `muốn` |
| `hiêu`, `hiêuu` | hiểu | `tôi`, `không`, `chưa`, `muốn` |

Chỉ xét typo đã khai báo, khớp suffix của ngữ cảnh trái và cho đúng một
target. Từ hợp lệ, source được bảo vệ, chữ hoa, English, code/email/URL
giữ ưu tiên. Không tự biến mọi từ không dấu thành từ có dấu và không tự sửa
bằng edit distance. Khi thiếu/xung đột ngữ cảnh, Python có gợi ý tối đa 3
target; native giữ nguyên vì chưa có popup. Rule/cụm dữ liệu được soạn thủ
công, chưa có corpus độc lập hoặc precision/recall tiếng Việt tổng quát.

## Phạm vi dữ liệu và vòng đời

Host chỉ giữ **tối đa 3 từ hợp lệ vừa được chính host nhập**, mỗi từ tối đa
32 ký tự, trong RAM. Không đọc chữ đã có quanh con trỏ, giá trị UIA, clipboard
hoặc nội dung app; không ghi log, không gửi mạng và không lưu xuống đĩa.
Ngữ cảnh chỉ đi tiếp qua Space. Dấu câu, Enter/Tab, shortcut/paste, đổi focus,
mode, thao tác chuột/con trỏ, sửa bằng Backspace và undo làm mất ngữ cảnh.
Token code/mã/English hoặc từ chưa biết cũng ngắt chuỗi. Chữ đầu câu viết hoa
có thể dùng làm ngữ cảnh nếu dạng viết thường là từ đã biết.

Vì vậy, `tôi` đã có sẵn trong ô nhập trước khi host theo dõi không phải bằng
chứng để sửa `khoogn` tiếp theo. Host không chờ từ bên phải hay viết lại một
từ đã commit từ trước. Chỉ dùng cùng phạm vi editor an toàn hiện có; không
mở rộng policy ô nhập, không thay SendInput hoặc strategy Chrome omnibox.

Backspace ngay sau correction khôi phục token Unicode trước autocorrect
(`khôgn ` trong ca `khoogn`), giống contract undo của `tooii → tôii → tôi`.
Ngoại lệ cho token Unicode đó được nhớ trong phiên và lưu qua restart khi
**Học và lưu hàng chờ xem xét** bật. Gõ phím mới làm hết quyền undo lần trước.
Rule context vẫn chỉ ở RAM; hàng chờ duyệt thủ công có thể lưu riêng tối đa
3 token trái kèm đúng một từ nghi ngờ, không lưu toàn câu hay đọc surrounding
text từ ứng dụng. Xem [PERSONAL_DICTIONARY](PERSONAL_DICTIONARY.md).

TSF preview dùng chung core nhưng **tắt ngữ cảnh mới** vì vòng đời caret/
selection/focus chưa được xác minh trong app thật. 24 rule một từ vẫn có.
Chưa cài/bật TSF, chưa có mô hình ngôn ngữ hoặc dự đoán từ kế tiếp.

## Thử và phát triển

```powershell
.\scripts\python.cmd -m viet_keyboard compose "tooi khoogn bieets cacs chuwx..."
.\scripts\python.cmd -m viet_keyboard correct-text "tôi khoogn biết các chữ..."
.\scripts\python.cmd -m viet_keyboard correct "khoogn" --context "tôi"
.\scripts\python.cmd -m viet_keyboard correct-text "tôi khoogn biết" --protect "khoogn"
.\build\VietKeyboard.exe --benchmark-context | Out-String
```

`correct-text` nhận câu Unicode do người dùng cung cấp, giữ khoảng trắng/
dấu câu và không chạy Telex thêm lần nữa. `compose` nhận phím Telex/VNI;
`correct` vẫn nhận một token và có thể thêm prefix tường minh bằng `--context`.
Demo Tk có ô thử câu Unicode và dữ liệu mẫu mới. Tắt bộ gõ native bên ngoài
khi dùng demo để tránh xử lý hai lần.

Nguồn dữ liệu duy nhất là `data/context_rules.json`; loader kiểm tra schema,
NFC, target/prefix có trong dictionary và source không phải từ hợp lệ/English.
`scripts/generate_native_data.py` dùng cùng loader và sinh bảng index native.
Lookup native theo typo, chỉ kiểm tra vài prefix đã khai báo; không có I/O,
IPC/COM hoặc model trong hook.

`tests/context_cases.json` có 15 ca phím dùng chung Python/native và 16 ca
Unicode. Toàn bộ do dự án soạn, GPL-2.0-or-later. Test gồm câu mẫu, VNI,
capital, cụm hai từ, chain correction, no-context, English/name/code/URL,
punctuation, repeated spaces và parity `tooii`. Các ca riêng kiểm tra undo,
xung đột, NFC, giới hạn RAM, reset và data validation. Tập này phục vụ
regression, không dùng để suy ra chất lượng ngoài tập mẫu.

Mở rộng tiếp theo: thêm lỗi/cụm có bằng chứng và ca chống sửa nhầm độc lập;
gợi ý cạnh con trỏ trước khi mở rộng tự sửa mơ hồ; kiểm thử vòng đời TSF trước
khi bật ngữ cảnh ở backend đó. Mô hình thống kê/ngữ nghĩa là phần việc sau.
