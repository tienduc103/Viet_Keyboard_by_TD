# Test provenance

`upstream_telex.json` chứa 1.307 cặp đang bật trong `expectedTelexData` từ
[test/testunikey.cpp](https://github.com/fcitx/fcitx5-unikey/blob/ed9170c35c1a6275d105e03d7f9bc4f674c1469c/test/testunikey.cpp).
Copyright 2021 CSSlayer <wengxt@gmail.com>, GPL-2.0-or-later.
Các cặp comment-out không được lấy. Dữ liệu không đổi kỳ vọng upstream.

Upstream chạy bảng này với `SpellCheck=False`, `AutoNonVnRestore=False`; harness
Viet Keyboard by TD dùng đúng cấu hình đó. Các test integration khác dùng cấu hình MVP mặc
định (`True/True`). Không loại các ca khó để làm test pass.

Các test khác được viết cho Viet Keyboard by TD, GPL-2.0-or-later. Các ca bảo vệ là mẫu
regression và chưa phải corpus đại diện cho việc dùng hàng ngày.

`context_cases.json` là tập câu do dự án soạn, GPL-2.0-or-later. 15 ca phím
Telex/VNI dùng chung giữa Python và native; 16 ca Unicode kiểm tra câu và
bảo vệ. Không lấy từ nội dung app của người dùng. Đây là regression phục vụ
rule ngữ cảnh, không phải tập độc lập để công bố precision/recall thực tế.
`test_context.py` bổ sung thiếu/ngắt ngữ cảnh, xung đột candidate, NFC,
undo/ngoại lệ, backspace, giới hạn RAM và validation dữ liệu.

`syllable_cases.json` là danh sách từ hợp lệ và lỗi gõ do dự án soạn, GPL-2.0-or-later,
dùng chung cho Python (`test_syllable.py`) và native self-test để giữ hai bản khớp nhau.
`test_syllable.py` khóa lỗi đổi từ hợp lệ (`cô → có`, `tool → tôi`): từ hợp lệ không bị sửa
hay vào hàng chờ, lỗi gõ thật vẫn được sửa.

`scripts/test_activity_log.py` kiểm tra xoay vòng nhật ký và rà mọi lệnh `activityLog.write`
để chúng không nhận biến chứa chữ đã gõ. `scripts/test_integration.py` chạy harness phím
thật với thư mục state riêng, chỉ báo đạt khi thấy dòng kết quả, rồi kiểm tra log không
chứa chữ đã gõ; cần thoát Viet Keyboard by TD, tắt Caps Lock và không chạm phím khoảng một phút.

`test_personal.py` dùng fixture riêng dưới `.cache`: Unicode codec, tự lưu cặp,
không học rule chỉ đúng nhờ ngữ cảnh, restart/process mới, toggle mới nhất,
merge, bounds/corruption/atomic failure, suy luận lỗi Telex/dấu mới, bảo vệ
English/tên/code, hàng chờ nghi ngờ với ngữ cảnh giới hạn và correction không I/O.
Dismissed pair được kiểm tra qua codec/restart: không xếp lại đúng gợi ý và có
thể restore để cho phép gợi ý lại.
`scripts/test_personal_native.py` kiểm tra file chung
C++/Python và writer đồng thời. Harness học phím thật chỉ cho file `.cache`,
chạy hai process để kiểm tra sau restart; không ghi dữ liệu vào state thật.
