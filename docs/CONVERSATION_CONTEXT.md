# Bối cảnh cuộc trò chuyện được bàn giao

Tham chiếu ChatGPT: `6ac442aa-3220-83ec-8e83-71d5feea0558`, tên “Phần mềm sửa
lỗi bàn phím”. Nguồn là cached preview người dùng cung cấp trong yêu cầu ngày
06/10/2026. Đây là dữ liệu lịch sử, không phải tài liệu xác thực về giấy phép,
chất lượng hoặc tiến độ. Các nhận định đã được đối chiếu khi triển khai;
SOURCE_REVIEW ghi quyết định source hiện tại. Preview có một đoạn bị cắt ở
cuối phản hồi đầu tiên; không suy diễn phần không được cung cấp.

## Người dùng — câu hỏi đầu

“unikey là mã nguồn mở? tôi có thể dùng codex để tự phát triển trên phần mềm này không?”

## Trợ lý — phản hồi trong preview

Có — **phần lõi UniKey Input Method là mã nguồn mở theo GNU GPL**, nên về nguyên
tắc bạn có thể lấy mã nguồn, fork, sửa và phát triển thêm. Tài liệu UniKey cũng
nêu việc phân phối/chỉnh sửa tuân theo GPL; ngoài ra các dự án khác như Fcitx
UniKey đang dùng lại engine UniKey trong phần mềm mã nguồn mở. [Tham chiếu 0
trong chat gốc; URL không có trong preview.]

Điểm cần phân biệt là **UniKey bản Windows hoàn chỉnh hiện nay và “UniKey engine”
không nhất thiết đồng nghĩa toàn bộ mã nguồn GUI/Windows mới nhất đều đang được
phát hành đầy đủ, dễ build như một repo GitHub hiện đại**. Có các mirror mã GPL
và các dự án tích hợp engine, nhưng bạn nên kiểm tra đúng bộ source mà bạn định
fork trước khi bắt đầu. [Tham chiếu 1 trong chat gốc; URL không có trong preview.]

Bạn hoàn toàn có thể dùng **Codex** để phát triển một bản riêng. Hướng đi tôi
thấy rất hợp với nhu cầu vừa trao đổi là giữ engine gõ Telex/VNI của UniKey,
rồi thêm một lớp:

**phím gõ → UniKey engine → bộ phát hiện lỗi → autocorrect → xuất chữ**

Ví dụ bạn có thể bổ sung:

- `ngừoi` → `người`
- `đươc` → `được`
- `khongg` → `không`
- `tôii` → `tôi`
- học những lỗi người dùng thường mắc
- gợi ý 2–3 từ cạnh con trỏ giống điện thoại
- dùng từ điển tiếng Việt + edit distance
- sau này có thể thêm mô hình ngôn ngữ nhỏ chạy local để xét ngữ cảnh.

Đây là bài toán mà Codex làm khá phù hợp vì nó có thể đọc toàn bộ repository,
xác định pipeline xử lý phím, viết test, sửa C/C++, build thử rồi lặp lại.

Về giấy phép, nếu bạn **phân phối phiên bản đã sửa dựa trên code GPL**, bạn sẽ
phải tuân thủ GPL, bao gồm nghĩa vụ cung cấp mã nguồn tương ứng và giữ các
quyền GPL cho phần phái sinh. Nếu chỉ tự sửa để dùng cá nhân thì đơn giản hơn nhiều.

Nếu mục tiêu của bạn là **“UniKey nhưng có autocorrect tiếng Việt kiểu Gboard”**,
tôi nghĩ nên làm theo 3 giai đoạn:

1. **Fork và build được UniKey/engine nguyên bản.**
2. Thêm autocorrect không-AI trước: từ điển + khoảng cách Levenshtein + quy tắc lỗi Telex.
3. Sau khi ổn định mới thêm **context-aware correction**, chẳng hạn:

[Preview kết thúc phản hồi tại đây.]

## Người dùng — câu hỏi thời gian

“thời gian phát triển tool này có lâu ko ?”

## Trợ lý — phản hồi ước lượng trong preview

Không quá lâu nếu mục tiêu ban đầu chỉ là một bản **autocorrect tiếng Việt chạy
được trên Windows**.

Ước lượng thực tế, nếu dùng Codex hỗ trợ mạnh:

- **Bản thử nghiệm đầu tiên:** khoảng 1–3 ngày. Có thể sửa được các lỗi đơn giản
  như `ngừoi → người`, `đươc → được`, `tôii → tôi`.
- **Bản dùng ổn hàng ngày:** khoảng 1–2 tuần. Cần xử lý xung đột với Telex,
  danh sách ngoại lệ, từ tiếng Anh, tên riêng, độ trễ, undo khi sửa sai.
- **Bản gần trải nghiệm Gboard:** thường 1–3 tháng hoặc hơn, vì lúc đó phải có
  mô hình ngữ cảnh, ranking từ thay thế, học thói quen người dùng và UI gợi ý từ.

Phần khó nhất không phải viết thuật toán sửa lỗi, mà là tránh **sửa sai những
từ người dùng cố tình gõ đúng**. Ví dụ `Lan`, `AI`, mã cổ phiếu, tên công ty,
tiếng Anh xen tiếng Việt… Nếu autocorrect quá mạnh thì sẽ rất khó chịu.

Nếu làm cho **chính bạn sử dụng trước**, tôi nghĩ dự án này khá khả thi: bắt
đầu bằng khoảng 20–30 quy tắc lỗi phổ biến + từ điển tiếng Việt, rồi mở rộng
dần. Codex có thể rút ngắn đáng kể phần đọc code, viết test và sửa lỗi tích hợp.

Tôi đánh giá một MVP tốt có thể làm trong **vài ngày**, chứ không phải dự án
kéo dài hàng tháng.

## Người dùng — yêu cầu thực hiện trong chat gốc

“có, thực hiện ngay. chuyển đoạn chat này sang Codex, tạo Project mới với tên: Viet Keyboard by TD”

## Yêu cầu bàn giao hiện tại

“Continuing from Phần mềm sửa lỗi bàn phím: Tạo một project mới tên ‘Bàn phím
Viet Keyboard by TD’. Mục tiêu: phát triển bộ gõ tiếng Việt cho Windows theo hướng
fork/tận dụng UniKey engine (nếu giấy phép và source phù hợp), bổ sung
autocorrect tiếng Việt gần trải nghiệm Gboard. Bắt đầu bằng MVP local, không
AI: build được engine gõ Telex/VNI, thêm lớp autocorrect cho các lỗi phổ biến
như ‘ngừoi→người’, ‘đươc→được’, ‘tôii→tôi’, có từ điển + edit distance +
rule-based correction, ưu tiên độ trễ thấp và tránh sửa sai tên riêng/tiếng
Anh/mã chứng khoán. Hãy kiểm tra source UniKey phù hợp để fork, giấy phép GPL,
cấu trúc repo, tạo README kế hoạch, scaffold project, test harness, và triển
khai bước đầu. Giữ toàn bộ bối cảnh từ cuộc trò chuyện này làm yêu cầu sản phẩm.”

## Cách chuyển bối cảnh thành yêu cầu

Yêu cầu bàn giao là phạm vi triển khai hiện tại. Các ví dụ, ưu tiên và giai
đoạn trước được giữ trong PRODUCT_REQUIREMENTS và PLAN. Các ước lượng thời
gian được giữ như lịch sử và không dùng làm cam kết. “Gboard” là đích trải
nghiệm dài hạn; MVP hiện tại không nhận là đạt tương đương Gboard.

## Yêu cầu tiếp theo trong Codex

“tich hop luon bo go vao windows de dung va phat trien” — mở rộng phạm vi
sang host Windows dùng được ngoài demo, đồng thời giữ source/build/harness.

Trong khi kiểm thử, UniKey chạy song song gây biến đổi phím hai lần. Người
dùng đã trả lời “Đã thoát UniKey”. Harness Windows sau đó đạt đủ 8 tình huống.
Yêu cầu này được phản ánh trong PRODUCT_REQUIREMENTS, PLAN và hướng dẫn
WINDOWS_INTEGRATION; các mốc ban đầu được giữ để thấy phạm vi phát triển.
