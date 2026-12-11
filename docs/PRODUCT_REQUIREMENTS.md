# Yêu cầu sản phẩm — Viet Keyboard by TD

Ngày khởi tạo: 06/10/2026 (Asia/Saigon). Chủ dự án: người dùng cuộc trò chuyện.
Tham chiếu: “Phần mềm sửa lỗi bàn phím”, conversation
`6ac442aa-3220-83ec-8e83-71d5feea0558`.

## Mục tiêu

Phát triển bộ gõ tiếng Việt cho Windows, hướng fork/tận dụng UniKey engine nếu
source và giấy phép phù hợp; bổ sung autocorrect gần trải nghiệm Gboard.
Bắt đầu bằng MVP dùng cá nhân, toàn bộ xử lý local, không AI.

## Yêu cầu đã chốt

- Project mới tên **Viet Keyboard by TD**.
- Build được engine gõ Telex/VNI thật; không thay bằng bộ gõ giả lập quy tắc.
- Pipeline: phím → UniKey → phát hiện lỗi → autocorrect → văn bản.
- Sửa các ví dụ `ngừoi→người`, `đươc→được`, `tôii→tôi`; `khongg→không`
  là ví dụ bổ sung trong cuộc trò chuyện ban đầu.
- Từ điển + edit distance + quy tắc lỗi Telex; baseline khoảng 20–30 quy tắc.
- Ưu tiên độ trễ thấp, tránh sửa sai tên riêng, tiếng Anh, tên công ty, mã chứng
  khoán, ví dụ `Lan`, `AI`, `FPT`.
- Có ngoại lệ, công tắc tắt sửa, hoàn tác và hướng mở rộng học lỗi cá nhân.
- Giữ source provenance, version pin, copyright và nghĩa vụ GPL khi phân phối.
- README kế hoạch, scaffold, test harness và triển khai bước đầu ngay.

## Hành vi MVP

Sửa tại ranh giới từ. Từ đã hợp lệ, chữ hoa hoặc token có ký hiệu/số được giữ.
Quy tắc typo rõ ràng tự sửa; trường hợp edit distance chưa chắc chỉ đưa gợi ý.
NFC được dùng cho tra cứu, không tự viết lại nội dung hợp lệ chỉ để normalize.
Gợi ý tối đa ba từ. Hoàn tác ghi ngoại lệ trong bộ nhớ phiên.

## Tiêu chí nghiệm thu bước đầu

1. Build ra DLL Windows x64 và gọi được engine từ host local.
2. Telex/VNI chuyển câu chuẩn; adapter thay thế theo ký tự Unicode, không xóa
   theo byte UTF-8; kiểm tra Backspace/reset và nhiều session.
3. Ba ví dụ bắt buộc cho kết quả đúng; 24 quy tắc không sửa tiếp từ đích.
4. Bộ mẫu chống sửa sai giữ nguyên tên/chữ hoa/English/ticker/code/emoji.
5. Từ lạ không bị ép thành từ gần nhất; tắt autocorrect và ngoại lệ hoạt động.
6. Tất cả regression chạy được offline sau build; có benchmark tái lập.

Mục tiêu hiệu năng: p95 adapter một phím dưới 1 ms và p95 autocorrect boundary
dưới 5 ms trên máy kiểm thử, sau warmup. Đây là mục tiêu engineering, không
thay thế đo tích hợp Windows hay chất lượng sản phẩm ngoài tập mẫu.

## Những việc thuộc giai đoạn sau

TSF; popup cạnh con trỏ; từ điển sản xuất; mô hình ngữ cảnh; giao diện cài đặt;
installer và ký số. Learning local đã được yêu cầu bổ sung bên dưới.
Phạm vi scaffold ban đầu chưa bao gồm hook. Yêu cầu bổ sung bên dưới cho phép
tích hợp host Windows; chưa yêu cầu thay bộ gõ mặc định trong danh sách layout.

## Yêu cầu bổ sung — tích hợp Windows

Người dùng yêu cầu: “tich hop luon bo go vao windows de dung va phat trien”.
Triển khai host Windows để gõ ngoài demo, chạy local không AI, giữ khả năng
phát triển/build từ source. Cài lối tắt Start Menu và bật để dùng thử.

MVP 0.2 dùng C++ keyboard hook/SendInput; Telex/VNI, 24 rule, hoàn tác,
tray/hotkey. Từ điển/edit distance đầy đủ vẫn có ở Python; host chỉ tự sửa
rule đã xác nhận. Không log phím hoặc văn bản, không đọc clipboard, bỏ qua ô
mật khẩu/readonly/không phân loại được và process có quyền cao hơn.
Autostart là công tắc người dùng chủ động chọn. TSF và popup là mốc sau.

Các mốc “1–3 ngày thử nghiệm”, “1–2 tuần dùng hàng ngày”, “1–3 tháng gần Gboard”
trong chat cũ là ước lượng lịch sử, không phải cam kết hoặc kết quả đã đạt.

## Yêu cầu bổ sung — sửa theo ngữ cảnh

Ngày 06/10/2026, người dùng yêu cầu đọc repo và phát triển sửa từ theo ngữ
cảnh, ví dụ `tôi khoogn biết các chữ...`. Bước đầu dùng rule local với prefix
trái từ tối đa 3 từ hợp lệ vừa được chính host gõ; không đọc nội dung app,
clipboard hoặc lưu dữ liệu gõ. Từ lạ/mơ hồ thiếu bằng chứng vẫn giữ nguyên,
giữ tắt autocorrect, undo/ngoại lệ và các policy ô nhập hiện có.
Chi tiết hành vi đã triển khai tại `CONTEXT_CORRECTION.md`.

## Yêu cầu bổ sung — học và lưu từ lâu dài

Ngày 06/10/2026, người dùng yêu cầu học/lưu từ lâu dài, sau đó bật
tự động ghi cặp sửa và ngoại lệ. Lưu local cặp autocorrect an toàn đã
áp dụng, token đã hoàn tác và lựa chọn nhập tường minh; có bật/tắt,
xem/thêm/xóa và nhớ qua restart. Không ghi lịch sử câu/phím hoặc
thu thập văn bản từ app khác; không cần cloud/AI/Python để dùng host Windows.
Kiểm thử persistence, native/Python parity, lỗi file, merge và restart với
fixture tách khỏi dữ liệu thật. Phạm vi triển khai tại PERSONAL_DICTIONARY.

## Yêu cầu bổ sung — suy ra lỗi mới và tự học

Ngày 07/10/2026, người dùng yêu cầu chế độ học suy ra từ đúng từ một lỗi mới
và thêm cặp đó vào từ điển cá nhân. Suy luận phải local, chỉ tự áp dụng khi có
một ứng viên từ điển đủ mạnh và duy nhất; bảo vệ English, tên, code, từ hợp lệ
và giữ nguyên trường hợp mơ hồ. Chỉ lưu cặp token thực tế đã áp dụng, không lưu
câu/phím/app/thời điểm và không biến rule phụ thuộc ngữ cảnh thành rule vô điều kiện.

## Yêu cầu bổ sung — bảng từ nghi ngờ để duyệt học

Ngày 07/10/2026, người dùng yêu cầu một bảng từ nghi ngờ có ngữ cảnh để duyệt
thủ công và học nhanh hơn. Hàng chờ phải local, chỉ nhận token có gợi ý, giữ
tối đa 3 token trái do Viet Keyboard by TD tự gõ và không đọc surrounding text của app.
Người dùng có thể sửa target rồi cho phép học, giữ nguyên hoặc bỏ hàng; chỉ
phê duyệt mới tạo cặp sửa vô điều kiện. Không lưu toàn câu/app/thời điểm/clipboard.

Ngày 07/10/2026, người dùng bổ sung: cặp đã loại khỏi hàng chờ phải được lưu
qua restart để không gợi ý lại, đồng thời có danh sách riêng cho phép xóa quyết
định loại bỏ khi cần. Phạm vi chặn là đúng cặp `source → suggestion`, không
chặn vĩnh viễn mọi gợi ý khác cho cùng source.
