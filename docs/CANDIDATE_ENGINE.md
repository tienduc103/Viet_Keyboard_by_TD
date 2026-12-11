# Bộ tìm ứng viên native (candidate engine)

Ngày 30/11/2026. Làm theo 4 vai lần lượt: Architect → Engineer → Reviewer → Optimizer.
Mỗi mục bên dưới là đầu ra của một vai và có ghi rõ bằng chứng.

## 1. Architect: kiến trúc

### Vấn đề

Host C++ tìm ứng viên sửa lỗi bằng cách **duyệt tuyến tính** `vgdata::novelCandidates`
và chạy edit distance đầy đủ với từng từ, ở ba chỗ: `inferNovel` có hai nhánh,
`reviewSuggestion` có ba nhánh. Mỗi lần chạy tốn O(N·L²), với N là số từ và L là độ dài từ,
và chạy ngay trên luồng hook bàn phím ở mỗi dấu cách. Với 66 ứng viên hiện nay thì
không sao. Nhưng việc tiếp theo đã nêu trong STATUS là dùng từ điển lớn hơn. Với
khoảng 6.000–15.000 âm tiết, cách duyệt này đè trực tiếp lên độ trễ phím, mà Windows
tự gỡ hook nếu callback chạy quá `LowLevelHooksTimeout`.

Hiện cũng chưa có API trả **nhiều** ứng viên đã xếp hạng. `reviewSuggestion` chỉ trả
một từ, nên chưa có nền để làm popup gợi ý kiểu Gboard.

### Mục tiêu và giới hạn

| Mục tiêu | Tiêu chí đo |
|---|---|
| Không đổi hành vi sửa và gợi ý đang có | So khác biệt (differential test) giữa cách tuyến tính cũ và chỉ mục mới trên mọi đầu vào sinh ra: 0 khác biệt |
| Truy vấn dưới tuyến tính | p99 truy vấn < 50 µs với từ điển khoảng 10.000 âm tiết |
| Bộ nhớ có giới hạn | Chỉ mục < 8 MB với 10.000 mục |
| Có API top-k | `suggestions(word, k)` trả tối đa k ứng viên, thứ tự cố định |
| Không I/O, không cấp phát lớn trên luồng hook | Chỉ mục dựng một lần lúc khởi động, sau đó chỉ đọc |

Ngoài phạm vi: popup UI, mô hình ngữ nghĩa, dự đoán từ tiếp theo, nạp chỉ mục vào TSF.
TSF vẫn tắt suy luận như trước. Tài liệu không được báo rằng các tính năng này đã có.

### Thành phần

```
data/*.json ──generate_native_data.py──► generated_data.hpp (vgdata::novelCandidates)
                                                 │
native/text_metrics.hpp  (thuần, không UniKey)   │
  normalize · lower · accentSkeleton · telexDistance · evidence
        │                                        │
        ▼                                        ▼
native/candidate_index.hpp  ◄──── dựng 1 lần (static, thread-safe)
  CandidateIndex
   ├─ bySkeleton : skeleton → [id]          (khong → không; tôii cùng khung)
   ├─ keyDeletes : deletes≤2(Telex keys) → [id]   (nguoif ↔ nguwowif)
   └─ targetDeletes : deletes≤2(target) → [id]    (đăgn ↔ đang)
  query: sinh deletes của đầu vào → gộp id → kiểm tra bằng telexDistance → lọc evidence
        │
        ▼
native/windows_core.hpp  Corrector::inferNovel / reviewSuggestion / suggestions(k)
        │
        ├─ windows_host.cpp (hook, self-test)
        └─ tsf_service.cpp  (novelInference=false, không đổi)

native/candidate_tool.cpp ─► build/viet_keyboard_candidates.exe
  --verify : so tuyến tính cũ với chỉ mục trên bộ đầu vào lớn
  --bench  : đo độ trễ và bộ nhớ, từ điển thật và từ điển tổng hợp
```

### Quyết định thiết kế

1. **Symmetric delete (SymSpell) độ sâu 2** cho khóa Telex và từ đích. Hai chuỗi có khoảng
   cách OSA ≤ 2 (gồm cả đảo hai chữ kề nhau) luôn có chung ít nhất một biến thể sau khi
   xóa tối đa 2 ký tự mỗi bên. Lý do: mỗi lần thay chữ là một lần xóa ở mỗi bên, mỗi
   lần chèn là một lần xóa ở một bên, mỗi lần đảo là xóa một trong hai chữ ở mỗi bên.
   Nên chỉ mục **không bỏ sót**, và mọi ứng viên vẫn được kiểm tra lại bằng đúng hàm
   `telexDistance` cũ, nên **không thêm** kết quả sai.
2. **Giữ nguyên logic quyết định.** Chỉ thay bước "lấy tập ứng viên". Thứ tự xếp hạng,
   bằng chứng `strongTelexEvidence` và `reviewTelexEvidence`, lọc chữ đầu và độ dài vẫn
   dùng đúng code cũ. Muốn đổi hành vi thì phải có quyết định sản phẩm riêng.
3. **Tách `text_metrics.hpp`** khỏi `windows_core.hpp` (chuyển nguyên văn, không sửa
   logic), để chỉ mục và công cụ kiểm thử build được mà không cần UniKey hay hook.
4. **Chỉ đọc sau khi dựng.** Một thể hiện `static const` chung cho mọi `Corrector`.
   Hook, TSF và self-test chỉ đọc nên an toàn khi dùng từ nhiều luồng.
5. **Giữ lại đường tuyến tính làm chuẩn** (`linear*` trong công cụ kiểm thử, không nằm
   trong host), để mọi thay đổi sau này có oracle so sánh.

### Rủi ro đã thấy trước

| Rủi ro | Giảm thiểu |
|---|---|
| Bộ nhớ của deletes tăng theo C(L,2): khoảng 30 biến thể mỗi mục | Optimizer đo; nếu vượt ngân sách thì chuyển sang khóa băm 64-bit trong mảng phẳng |
| Thứ tự duyệt khác làm đổi kết quả khi hai ứng viên bằng điểm | Duyệt id theo thứ tự tăng dần, đúng thứ tự mảng gốc; differential test bắt lỗi |
| Python `candidates()` khác native | Ghi vào mục Review, không âm thầm đổi |

## 2. Engineer: bản triển khai đầu

| Tệp | Nội dung |
|---|---|
| `native/text_metrics.hpp` | Chuyển nguyên văn các hàm thuần từ `windows_core.hpp` |
| `native/candidate_index.hpp` | `CandidateIndex` (3 chỉ mục), `inferNovelTarget`, `rankedSuggestions(k)` |
| `native/windows_core.hpp` | `inferNovel`/`reviewSuggestion` gọi chỉ mục; thêm `Corrector::suggestions(word, k)` |
| `native/candidate_tool.cpp` | Oracle tuyến tính cũ, `--verify` và `--bench` |
| `scripts/candidate_corpus.py` | 19.084 âm tiết hợp lệ (17.903 có dấu), 64.118 truy vấn dạng gõ sai |
| `scripts/build_candidate_tool.py` | Build `build/viet_keyboard_candidates.exe` |

Bằng chứng (30/11/2026, cùng máy, `-O2`):

- `--verify` **0 khác biệt** trên 64.118 truy vấn × 2 từ điển (65 và 17.903 mục), gồm cả
  đường lọc `dismissed` (1.934 và 8.421 cặp). Host `--self-test`: 3.389 check đạt.
- Benchmark của bản này:

| Từ điển | Hàm | Tuyến tính p99 | Chỉ mục p99 | Bộ nhớ chỉ mục |
|---|---|---|---|---|
| 65 mục | suggest | 12,4 µs | 4,0 µs | 172 KiB |
| 17.903 mục | infer | 2.175 µs | 33 µs | 13.960 KiB |
| 17.903 mục | suggest | 3.797 µs | **308 µs** | |

Nhanh hơn 12–65 lần nhưng **chưa đạt** ngân sách (p99 < 50 µs, < 8 MB).

## 3. Reviewer: điểm yếu

| # | Mức | Vấn đề | Bằng chứng | Hướng sửa |
|---|---|---|---|---|
| R1 | Cao | Posting list của biến thể ngắn quá dài: `n` 1.487, `ng` 1.067, `""` 1.180 id. Truy vấn có dấu ở p99 phải kiểm tra 2.872 ứng viên | Đếm trên `syllables.tsv` | Lọc rẻ trước DP: chênh độ dài và chữ ký chữ cái; DP chạy trong dải |
| R2 | Cao | `telexDistance` cấp phát 3 `std::vector` mỗi lần gọi, trên luồng hook | Đọc code | DP trên mảng stack, có dải `abs(i-j) ≤ 2`, kết quả giống hệt (kiểm tra tương đương) |
| R3 | Cao | Chỉ mục `static` dựng **lười** ở lần gọi đầu, tức ở phím cách đầu tiên trong hook. 17.903 mục mất 50 ms, dễ chạm `LowLevelHooksTimeout` | `build_ms` 49,56 | Dựng sẵn trong constructor `Corrector`, chạy ở luồng chính lúc khởi động |
| R4 | Trung bình | `unordered_map<wstring, vector>` tốn 13,9 MB vì mỗi node một cấp phát | `index_working_set_kib` | Mảng phẳng: băm 32-bit đã sắp xếp + offset + id; va chạm băm chỉ thêm ứng viên, vẫn được kiểm tra lại |
| R5 | Trung bình | Mỗi truy vấn tạo khoảng 30 `wstring` biến thể, rồi sort và unique danh sách id | Đọc code | Băm biến thể không cấp phát; khử trùng bằng tem epoch, không sort, vì quyết định không phụ thuộc thứ tự |
| R6 | Trung bình | Khóa Telex luôn phải trùng chữ đầu (`keys[0]==word[0]`) nhưng chỉ mục không tận dụng | Phân vùng theo chữ đầu: posting max 271 → 92 | Băm chữ đầu cùng biến thể của phần đuôi |
| R7 | Thấp, có sẵn | Python `candidates()` cắt `sorted(pool)[:256]` theo **thứ tự chữ cái trước khi xếp hạng**. Với từ điển lớn, ứng viên tốt nhất có thể bị bỏ | Đọc `viet_keyboard/correction.py` | Xếp hạng toàn bộ rồi mới cắt top 3 |
| R8 | Thấp, có sẵn | Python và native xếp gợi ý có dấu khác nhau: Python dùng mọi từ và xét `-frequency`, native chỉ dùng từ có tần suất ≥ 80 và xét theo chữ | Đọc code | Ghi lại, chưa đổi vì đây là quyết định sản phẩm |
| R9 | Thấp | `suggestions(k)` chưa có test trong host; công cụ `--verify` chưa nằm trong `Kiem tra.cmd` | | Thêm check self-test và `scripts/test_candidates.py` |

Không phải lỗi: bản Engineer bỏ kiểm tra lại khung không dấu sau khi tra map. Như vậy
là đúng với map chính xác, nhưng **bắt buộc** phải thêm lại kiểm tra khi chuyển sang băm (R4).

## 4. Optimizer: đã sửa gì, đo được gì

| Review | Thay đổi | Kết quả |
|---|---|---|
| R1 | Lọc chữ ký chữ cái 32-bit trước DP: một lần sửa đổi tối đa 2 bit, nên `popcount(x^y) ≤ 2d` là cận dưới an toàn. Tìm hai tầng cho nhánh có dấu: biến thể xóa ≤ 1 tìm được **mọi** ứng viên cách 1; đủ `limit` đích thì dừng, chưa đủ mới quét tầng 2 và bỏ qua id đã kiểm | p99 suggest 308 → khoảng 50–60 µs (tập đầy đủ) |
| R2 | `fastDistance`: cùng công thức OSA, 3 hàng trên stack, không cấp phát | Bằng nhau trên **15.779.004** cặp |
| R3 | `Corrector()` gọi `defaultCandidateIndex()` | Hook không bao giờ dựng chỉ mục |
| R4 | 3 mảng phẳng (băm đã sắp xếp, offset, id) cho mỗi chỉ mục; khung không dấu được kiểm tra lại sau khi tra băm | 13.960 → **5.128 KiB** (17.903 mục) |
| R5 | Băm biến thể không tạo chuỗi; khử trùng bằng bitset; bỏ sort id | |
| R6 | Khóa Telex: băm chữ đầu làm seed, biến thể chỉ trên phần đuôi | |
| R7 | Python `candidates()` xếp hạng toàn bộ pool rồi mới cắt | Python 67 test đạt |
| R9 | Thêm 13 check top-k vào `--self-test`; `scripts/test_candidates.py` nằm trong `Kiem tra.cmd` (tập mẫu 1/8 cho từ điển lớn, `--full` để chạy đủ) | Native 3.402 check |

Đã thử nhưng **bỏ**: đưa độ dài và chữ ký vào mảng `uint8` riêng để giảm cache miss.
Đo A/B xen kẽ 4 lượt: p99 tốt hơn 0–5%, nằm trong mức nhiễu. Không có lợi ích đo được
nên không giữ thêm code.

### Số đo bản cuối (17.903 mục, 30/11/2026)

Máy đang chạy đồng thời khoảng 9 phiên khác (build, test). Giữa các lượt, đường tuyến tính
dao động tới 1,8 lần, nên bảng ghi khoảng giá trị qua nhiều lượt, không phải một con số.

| Tập truy vấn | Hàm | Tuyến tính p99 | Chỉ mục p50 / p95 / p99 |
|---|---|---|---|
| 64.118 đầu vào dạng gõ sai | infer | 2,1–3,8 ms | 0,2 / 6 / 10 µs |
| 64.118 đầu vào dạng gõ sai | suggest | 3,8–4,6 ms | 8 / 27–33 / 48–63 µs |
| 20.908 token có dấu không hợp lệ (đúng tập host gửi vào nhánh này) | suggest | 2,9–5,4 ms | 7 / 40–48 / **83–116 µs** |
| 65 mục (bảng thật hiện nay) | suggest | 10–12 µs | 0,5 / 1,0 / 1,4 µs |

Dựng chỉ mục: 35–48 ms cho 17.903 mục, 0,12 ms cho bảng thật, chạy ở luồng khởi động.

### Ngân sách đặt ra ở mục 1

| Tiêu chí | Kết quả |
|---|---|
| 0 khác biệt so với oracle | **Đạt**: 64.118 truy vấn × 2 từ điển × top-1/3/5, có `dismissed` |
| Bộ nhớ < 8 MB với khoảng 10.000 mục | **Đạt**: 5,1 MB với 17.903 mục |
| p99 < 50 µs | **Đạt một phần**: infer 10 µs; suggest ở tập đầy đủ khoảng 50–60 µs; ở tập host **83–116 µs, chưa đạt** |
| Không dựng chỉ mục trong hook | **Đạt** |

### Việc tiếp theo đề xuất (chưa làm)

1. ~~**Đưa gợi ý review ra khỏi luồng hook.**~~ Đã làm, xem mục 5. `reviewSuggestion` chỉ dùng để xếp hàng chờ
   duyệt, không cần trả kết quả đồng bộ. Hook chỉ cần đẩy `(token, ngữ cảnh)` sang worker
   lưu cá nhân sẵn có. Khi đó hook chỉ còn `inferNovel` (p99 khoảng 10 µs), và giới hạn
   p99 của suggest không còn quan trọng. Việc này sửa `windows_host.cpp`, file nhiều
   phiên khác đang sửa, nên cần phối hợp trước.
2. Có từ điển lớn thật (giấy phép rõ ràng) thì chạy lại `--bench` với dữ liệu đó, vì tần
   suất của `syllables.tsv` là giả.
3. Popup gợi ý dùng `Corrector::suggestions(word, 3)`: cần thiết kế UI và quyết định sản phẩm riêng.

## 5. Gợi ý review ra khỏi callback hook (30/11/2026)

Hook và cửa sổ host chạy chung một luồng. Phím chỉ bị giữ trong lúc callback chạy, nên
không cần thêm luồng mới: chỉ cần dời việc xếp hạng ra sau khi callback trả về.

| Bước | Ở đâu | Việc |
|---|---|---|
| 1 | Hook, `Composition::boundary` | `deferReview=true`: chỉ chạy bộ lọc rẻ `Corrector::reviewEligible` và đánh dấu `reviewSource`/`reviewContext`; `reviewSuggestion` để trống |
| 2 | Hook | `deferSuspicion` đẩy `(token, ngữ cảnh)` vào `pendingReviews` (tối đa 16, chỉ RAM, không log) rồi `PostMessage(ReviewCompute)` |
| 3 | Cửa sổ host, sau callback | `computePendingReviews` gọi `reviewSuggestion` với trạng thái hiện tại (tôn trọng lựa chọn vừa lưu), rồi `queueSuspicion` như trước |

Mặc định `deferReview=false`, nên TSF, Python và các test cũ giữ nguyên hành vi; chỉ host
hook bật cờ này lúc khởi động. Quá 16 token chờ thì bỏ hàng review tùy chọn, không mất phím
và không đổi chữ đã gõ.

**Kiểm chứng:** self-test thêm các check: token được đánh dấu, gợi ý tính sau giống hệt
đường đồng bộ, đánh dấu không bao giờ thêm hàng mà đường đồng bộ từ chối, và
`reviewEligible` là tập cha của `suggestions` trên mọi ca âm tiết hợp lệ. Native **3.783** check đạt.

**Đo `--benchmark-boundary`** (phần chạy trong hook, bảng thật 65 mục, 20.000 mẫu, 3 lượt):

| Chế độ | p50 | p95 | p99 |
|---|---|---|---|
| Đồng bộ (cũ) | 3,0–4,3 µs | 6,5–7,7 µs | 7,3–8,6 µs |
| Trì hoãn | 2,5–3,0 µs | 4,5–5,4 µs | 5,8 µs (một lượt nhiễu 24,9) |

Với từ điển lớn, phần lợi chính là 83–116 µs p99 của suggest (mục 4) không còn trong
callback. Đây là suy luận từ hai số đo trên, **chưa đo** bằng host chạy với từ điển lớn.

**Chưa xác minh:** `test_integration.py` (phím thật, kiểm hàng chờ review qua hook thật)
và `test_personal_focus.py`, vì cả hai cần thoát host đang chạy và chiếm foreground.

## 6. Chuyển lên master (nhánh `feature/candidate-index`, 30/11/2026)

Các mục 1–5 được làm trên bản sao dựa trên bản 0.3.0. Nhánh này dựng lại cùng thay đổi trên
master `16fa31e`, sau khi host đã tách thành `native/host/*.hpp` (người tách module chỉ chỗ đặt).

| Khác với bản sao | Lý do |
|---|---|
| Bỏ `fastDistance`; chỉ mục gọi `telexDistance` | Master `97d9c9a` đã viết lại `telexDistance` không cấp phát heap, cùng công thức. Hai bản cùng việc là thừa |
| Bỏ `Corrector::candidateSkeletons` | Chỉ mục đã giữ khung không dấu của mọi mục |
| `deferReview = true` đặt trong `runHost` (`app.hpp`), không đặt trong `loadSettings` | Harness không gọi `loadSettings`; đặt ở `runHost` để `test_integration.py` chạy qua đường trì hoãn |
| Hook: `constants.hpp` (`ReviewCompute`, `ReviewQueueLimit`), `state.hpp` (`pendingReviews`, cuối file), `learning.hpp` (`deferSuspicion`/`computePendingReviews`, dùng `learningActive()`), `keyboard_hook.hpp` (giữ điều kiện `!foreignInjected`), `host_window.hpp`, `cli.hpp`, `self_test.hpp` | Theo quy tắc trong `native/host/README.md` |
| `candidate_tool --verify` không còn kiểm tra tương đương khoảng cách | Không còn hàm khoảng cách thứ hai |

**Bằng chứng trên nhánh:**

- So hành vi với **chính master**: một chương trình nhỏ build hai lần, với `windows_core.hpp` của
  `16fa31e` và với bản mới, in `correct`, `correct` có ngữ cảnh `tôi`, `inferNovel`, `reviewSuggestion`
  và `reviewSuggestion` khi có cặp bị loại cho 64.118 truy vấn: hai đầu ra **giống hệt từng byte**.
- `--self-test` **5.688** check (master 5.294 + 394 mới); vendor 19; Python 67; TSF 8; personal 64;
  log 8 + 18 lệnh ghi; `test_candidates.py` 0 khác biệt (bảng thật đủ, âm tiết theo mẫu 1/8).
- `--benchmark-boundary`, 3 lượt: đồng bộ p95 4,0–6,2 µs, p99 6,2–8,0 µs; trì hoãn p95 2,7–3,0 µs,
  p99 3,3–4,0 µs.
- Phím thật (người dùng duyệt D-04, 15:06–15:07, exe của nhánh SHA256 `2917e22ed2c5ff46…`):
  `test_integration.py` **32 ca** + học **17** + restart **2**, có đi qua nhánh review trì hoãn vì
  harness chạy `runHost`; `test_personal_focus.py` **6** check. Host của người dùng thoát khoảng 30 giây
  rồi mở lại bằng `build\VietKeyboard.exe` cũ ở repo chính, `running enabled telex autocorrect hook-ready learning-on`.
- **Chưa xác minh:** gõ thử trong ứng dụng thật (Zalo, Chrome, Word); CMake/MSVC chưa build.
