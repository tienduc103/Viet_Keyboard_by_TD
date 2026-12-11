# Kế hoạch phát triển

## Mốc 0 — Baseline có thể đo (đã triển khai bước đầu)

Repo Git local, yêu cầu và bối cảnh; snapshot UniKey có giấy phép/version/hash;
DLL x64, Telex/VNI, CLI, demo local, 24 quy tắc, từ điển nhỏ, gợi ý edit distance,
ngoại lệ, hoàn tác trong phiên; regression và benchmark.

Nghiệm thu: build thật, các ca bắt buộc đúng, anti-correction không đổi nội
dung, test upstream phù hợp cấu hình, latency core được đo. Xem TEST_REPORT.

## Mốc 1 — Chất lượng sửa lỗi

Thu thập tập mẫu độc lập có nguồn và quyền dùng rõ ràng. Bao gồm lỗi Telex,
VNI, dấu đặt sai, lặp/thiếu/đảo chữ, tiếng Anh xen kẽ, tên người/công ty/ticker,
code/URL/email. Không dùng văn bản gõ của người dùng làm log mặc định.

Đánh giá precision tự sửa, recall trên typo, tỉ lệ sửa sai, tỷ lệ hoàn tác,
latency p50/p95/p99 và bộ nhớ. Giữ tập kiểm thử chưa dùng khi soạn rule.
Mở rộng từ điển/candidate ranking sau khi kiểm tra license dữ liệu. Quy tắc
có ambiguity phải hạ xuống gợi ý. Bộ mẫu hữu hạn không chứng minh mọi tên
viết thường được bảo vệ.

## Mốc 2 — Tích hợp Windows

Theo yêu cầu bổ sung “tich hop luon bo go vao windows de dung va phat trien”,
MVP 0.2 đã thêm host native dùng keyboard hook/SendInput, không cần Python,
tray, hotkey, Telex/VNI, bảng correction native và shortcut Start Menu.
Harness phím Windows đã đạt 8 ca sau khi thoát UniKey. Đây là bước tích hợp
để dùng thử và phát triển, chưa phải host TSF cuối cùng.

Ưu tiên Text Services Framework (TSF) để quản lý composition/cursor/focus và
surrounding text đúng cách. Thiết kế host native C++ và giữ engine/corrector
qua giao diện ổn định; đánh giá chuyển autocorrect sang C++ nếu IPC/Python
làm latency tích hợp vượt ngân sách. Phạm vi scaffold ban đầu không có hook;
yêu cầu bổ sung của người dùng đã mở rộng phạm vi sang host Windows ở 0.2.

Hiện harness có 27 ca phím thật trong Edit do host tạo: Telex, VNI, correction,
undo, English/ticker, mode tắt/password/focus, inline selection, gõ giữa dòng,
ngữ cảnh, suy luận lỗi mới và reset sau di chuyển. Cần bổ sung delete/backspace, đổi mode,
paste, input scope và ứng dụng
32/64 bit, cùng worker UIA cross-process. Reset state khi không chắc ngữ cảnh;
không sửa xuyên ô nhập hoặc ô mật khẩu. Test thủ công Notepad, Chromium,
Office và app chat trước khi mở rộng phạm vi sử dụng.

Rà soát 06/10/2026 tại [ARCHITECTURE_REVIEW](ARCHITECTURE_REVIEW.md): engine
dùng chung, adapter theo app chỉ dành cho ngoại lệ. Nhánh TextEdit-only đã
được siết readonly. TSF 0.3-preview đã có activation, key sink, edit session
và composition, dùng lại UniKey/correction native. Phần còn lại là kiểm thử
registration/UAC và ma trận ứng dụng, VNI, mode/UI, installer và corpus parity
trước khi chuyển TSF thành backend mặc định.

## Mốc 3 — Trải nghiệm sử dụng

Gợi ý 2–3 từ cạnh con trỏ, chấp nhận bằng phím/chạm, undo thuận tiện; chế độ
per-app; import/export; installer có uninstall sạch và ký số. Cải thiện hỗ trợ English.
Đã triển khai 06/10/2026: từ điển cá nhân lưu local cho hook/Python,
tự lưu cặp autocorrect an toàn, hoàn tác thành ngoại lệ, cặp sửa/giữ từ
tường minh, manager/tray/CLI, atomic writer và
fixture restart. Không lưu lịch sử rule/câu. TSF chưa nạp lựa chọn cá nhân.

## Mốc 4 — Ngữ cảnh local (tùy chọn)

Đã có bước đầu 06/10/2026: rule typo có prefix trái, tối đa 3 từ vừa gõ trong
RAM, chung dữ liệu cho hook/Python. Câu `tôi khoogn biết các chữ...` có đường
sửa đã kiểm thử. Không đọc surrounding text, chưa có mô hình thống kê/ngữ
nghĩa/right-context hay popup; TSF tắt ngữ cảnh mới. Xem CONTEXT_CORRECTION.

So sánh rule/dictionary với mô hình nhỏ offline trên cùng tập đánh giá. Chỉ
thêm khi lợi ích sửa đúng vượt chi phí bộ nhớ/độ trễ và số lần sửa sai.
Không yêu cầu cloud hoặc API key để gõ. Tên Viet Keyboard by TD không hàm ý MVP dùng GPT.

## Ưu tiên gần nhất

1. Dùng host Windows và demo để rà các câu/lỗi thực tế, ghi mẫu tự chọn vào corpus local.
2. Hoàn thiện dataset và precision trước khi bật tự sửa dựa trên edit distance.
3. Kiểm thử TSF preview theo vòng đời composition và ma trận ứng dụng; hoàn
   thiện profile/UI/VNI trước khi chuyển đường mặc định.

Ước lượng thời gian ở chat cũ chỉ là tham khảo; các mốc được quyết định bằng
tiêu chí nghiệm thu và chất lượng, không dùng thời gian làm bằng chứng hoàn tất.
