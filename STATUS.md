# Tiến độ — Viet Keyboard by TD

> Trước 11/12/2026 dự án tên "Bàn phím VietGPT". Các mục bên dưới mục đầu tiên là nhật ký nên giữ
> nguyên tên cũ (`VietGPT.exe`, `vietgpt/`, `VIETGPT_*`, `%LOCALAPPDATA%\VietGPT`).

## Đưa lên GitHub — 12/12/2026 10:35 (phiên 56, D-13 đã duyệt)

- Repo (tạo private, chuyển **public** 12/12/2026 theo D-15) `https://github.com/tienduc103/Viet_Keyboard_by_TD`, remote `origin`, nhánh mặc định `master`
  (đã kiểm tra `git ls-remote`: khớp `f3367d9`). Chưa push nhánh `feature/dpapi-personal`, vì nó đã merge vào master.
  Đã xoá `.work\releases\Ban phim VietGPT-MVP.zip` (gói cũ ngày 05/11) theo yêu cầu.
- **CI chạy lần đầu và trượt** (run `48925724214`, bước "Build native engine"). Đây là đường CMake/MSVC từ trước tới
  giờ chưa được kiểm tra: `third_party/unikey/convert.cpp(144)` báo `error C3861: 'mkstemp': identifier not found`
  vì CMakeLists đặt `/UWIN32`. Build Zig không bị ảnh hưởng. Chưa sửa; muốn CI xanh phải sửa build CMake/MSVC mà
  không đổi source vendored, hoặc chuyển CI sang Zig. Có cảnh báo Node 20 bị deprecated cho checkout/setup-python đang ghim.
- **Đã sửa CI (D-14, chọn Zig):** workflow tải Zig 0.13.0 từ ziglang.org và kiểm tra SHA256 `d8599947…`. Hash này khớp
  index chính thức và khớp `.work\zig.zip` trên máy này. Sau đó build engine DLL, host, TSF và candidate tool như
  trên máy dev. **Run `48953342190` đạt (10 phút 16 giây):** vendor, Python 71, native 5.691, TSF 8, log 8 + 18,
  candidates 0 lệch (65 mục và 17.903 mục). Không chạy trên CI: `test_personal_native`, vì runner có quyền admin nên
  host bỏ qua `VIETKB_PERSONAL_FILE` theo thiết kế (lần chạy `48952383683` trượt ở check 4 vì lý do này);
  `test_personal_focus` và `test_integration` vì cần foreground. CMake/MSVC vẫn chưa build được, README đã ghi rõ.
- **Nâng action lên Node 24:** `actions/checkout` v7.0.1 `3d3c42e5…` và `actions/setup-python` v7.1.0 `6d4fd22b…`,
  vẫn ghim theo SHA; cả hai `action.yml` khai báo `node24`.
- **GitHub Release `v0.3.0`** (public, không phải draft): https://github.com/tienduc103/Viet_Keyboard_by_TD/releases/tag/v0.3.0.
  Tag có chú thích, trỏ `10cc4cb`, đúng commit mà source trong gói được lấy ra. File đính kèm
  `VietKeyboard-Setup-0.3.0.exe` 2.886.296 byte, digest GitHub `sha256:86628562…` khớp bản build chính thức.
- **CI Node 24:** run `48982135173` đạt, không còn cảnh báo Node 20. Run `48982273740` của tag `v0.3.0` trượt vì
  tag trỏ `10cc4cb`, commit còn workflow CMake/MSVC cũ. Không ảnh hưởng file setup; tag sau sẽ dùng workflow Zig.
- **Public (D-15):** trước khi chuyển đã rà 38 commit của `origin/master`: không có secret, file state/log hay
  `personal.tsv`; email commit đều là noreply. Người dùng chấp nhận để lịch sử công khai các thông tin về máy:
  tài khoản Windows, tên thư mục trên ổ D:, danh sách app cài và số mục từ điển cá nhân (không có nội dung từ).
  Đã kiểm tra truy cập ẩn danh: trang repo và file setup của release đều HTTP 200. Nhánh `feature/dpapi-personal` chỉ có ở máy.

## Trình cài cho máy khác — 12/12/2026 (phiên 56, D-10 và D-11 đã duyệt)

RULESET: VADS 1.1 @ vads-v1.1 (7d6d2cb23d3b); preflight exit 0 ("cần cập nhật hoặc xác nhận", vẫn làm được).

- **Mới:** `installer/VietKeyboard.iss` (Inno Setup 6.7.3, cài bằng `winget --scope user`) và
  `scripts/build_installer.py`. Cài theo người dùng, không cần admin, vào `%LOCALAPPDATA%\Programs\Viet Keyboard by TD`.
  Gói gồm `VietKeyboard.exe`, README, LICENSE/LICENSES, THIRD_PARTY_NOTICES và `source\` (git archive HEAD).
  Không kèm TSF DLL. Có lối tắt Start Menu; task Startup mặc định tắt. Trước khi cài hoặc gỡ, trình cài chạy
  `--quit`, rồi chờ `--status` báo not-running. Gỡ cài đặt chạy `--uninstall` để xoá lối tắt trỏ tới exe đã cài,
  và giữ `%LOCALAPPDATA%\VietKeyboard`. Exe chỉ import DLL hệ thống và UCRT, nên đặt `MinVersion=10.0`.
  Giao diện trình cài là tiếng Anh vì Inno không có Vietnamese.isl chính thức; nhãn task/Run viết tiếng Việt.
- **Đã thử trên máy này** (bản `--allow-dirty` từ HEAD `9df2985`, exe `5a7057fc…`), log ở `.cache\installer-test`:
  cài im lặng exit 0 → file đúng, exe trong gói đúng hash, lối tắt Start Menu trỏ tới bản cài, có khoá
  uninstall HKCU, host repo đang chạy được tắt. Chạy bản cài (`running … hook-ready`) → cài đè trong lúc nó chạy
  exit 0, không lỗi khoá file → gỡ im lặng exit 0: process đã tắt, thư mục/lối tắt/khoá uninstall đã xoá, hash
  `personal.tsv`/`windows.ini` không đổi, lối tắt Startup về repo giữ nguyên. Đã khôi phục host từ repo (PID 23084,
  `running enabled telex autocorrect hook-ready learning-on`, log không có WARN/ERROR). Start Menu trước đó vốn không có lối tắt.
- **Bản chính thức (D-12):** build sạch từ commit `10cc4cb` → `.work\releases\VietKeyboard-Setup-0.3.0.exe`, 2.886.296 byte,
  SHA256 `86628562f1638e497dec620cc798cfd8bad941f8ae0c339f1b6fedde2a0e4186`. Exe bên trong `5a7057fc…`. `source\` có 154 mục,
  gồm cả script trình cài. Bản này cùng script và exe với bản đã thử cài/gỡ, chỉ khác source đi kèm; chưa cài lại.
- **Chưa xác minh:** máy sạch hoặc máy khác (máy này không có Windows Sandbox); task Startup; SmartScreen;
  giao diện wizard khi cài không im lặng; host chạy quyền admin lúc cài (nhánh thông báo Ctrl+Shift+F12).

## Kiểm tra sau đổi tên/chuyển thư mục — 11/12/2026 11:30 (phiên 4f, D-09 đã duyệt)

RULESET: VADS 1.1 @ vads-v1.1 (7d6d2cb23d3b); preflight exit 1 (dự án chưa đăng ký VADS).

- **Đạt trên `build\VietKeyboard.exe` `5a7057fc…` (đúng hash mục dưới):** vendor 19, Python 71, native 5.691, TSF 8,
  personal 67, log 8 + 18, `test_candidates.py` 0 lệch. Host PID 72288 quyền thường, `running enabled telex
  autocorrect hook-ready learning-on`, log không có WARN/ERROR. Lối tắt Startup đúng exe mới. Source chỉ còn
  "VietGPT" ở phần tương thích dữ liệu cũ và tài liệu; không còn đường dẫn `D:\Documents\Codex\...`.
- **Đã sửa (D-09):** 2 lối tắt Desktop trỏ về thư mục cũ đã mất được trỏ lại vào repo: `Bat bo go Windows.cmd -
  Shortcut.lnk` và `Mo Viet Keyboard va XArena.cmd - Shortcut.lnk` (trước tên `Mo VietGPT va XArena…`). Bản gốc
  lưu ở `%LOCALAPPDATA%\VietKeyboard\shortcut-backup-20261211`.
- **Chưa xác minh:** `test_integration.py` và `test_personal_focus.py` (chiếm foreground, máy đang dùng). TSF chưa
  đăng ký trên máy. Mục Run của HKCU còn `UniKey` (`D:\UniKeyNT.exe`); lúc kiểm tra không chạy, nhưng nếu bật sẽ xung đột.

## Đổi tên thành Viet Keyboard by TD và chuyển repo — 11/12/2026 (phiên 62, D-08 đã duyệt)

RULESET: VADS 1.1 @ vads-v1.1 (7d6d2cb23d3b); preflight exit 1 (dự án chưa đăng ký VADS).

- **Vị trí:** repo chuyển từ `D:\Documents\Codex\2026-10-06\referenced-chatgpt-conversation-this-is-an\outputs\Bàn phím VietGPT`
  sang `D:\Projects\Viet_Keyboard_by_TD`, giữ nguyên lịch sử Git. Thư mục `work\` bên cạnh chuyển vào `.work\` (Git
  bỏ qua): Zig 0.13.0, `fcitx5-unikey`, `zig.zip`, file trung gian, `releases\Ban phim VietGPT-MVP.zip` và
  `AGENTS-workspace-cu.md`. Cache build cũ (978 MB) không chép; `scripts/toolchain.py` tìm Zig ở `.work\`.
- **Tên (`769dac7`):** hiển thị là "Viet Keyboard by TD"; `VietKeyboard.exe`, `VietKeyboard.TSF.dll`,
  `viet_keyboard_engine.dll`, `viet_keyboard_candidates.exe`, package `viet_keyboard`, namespace `viet_keyboard`,
  biến `VIETKB_*`, `%LOCALAPPDATA%\VietKeyboard`, log `viet_keyboard.log`, mutex/class `VietKeyboard.Windows.*`,
  lối tắt `Viet Keyboard by TD.lnk`, `Mo Viet Keyboard.cmd`. CLSID/profile GUID của TSF giữ nguyên.
- **Tương thích dữ liệu cũ:** đọc header `VietGPT-Personal\t1` và magic `VietGPT-Personal-DPAPI\t1`, lưu lại bằng
  tên mới. Entropy DPAPI giữ đúng chuỗi cũ (đổi thì không giải mã được). `windows.ini` còn mục `[VietGPT]` vẫn được
  đọc. Lần chạy đầu không có `VIETKB_STATE_DIR` thì nhập từ `%LOCALAPPDATA%\VietGPT`. Test mới: Python 1, native 3.
- **Kiểm thử trên `build\VietKeyboard.exe` SHA256 `5a7057fcec2659330cf26d67ad18569b98ca5fbe81571330b13f8e0d7c68f814`:**
  vendor 19, Python 71, native 5.691, TSF 8, personal 67, log 8 + 18, `test_candidates.py` 0 lệch,
  `test_personal_focus.py` 6. **`test_integration.py` chưa đạt do môi trường:** 2 lần trượt ở bước 4 rồi 3 với exe mới;
  exe cũ `bcd312a1` chạy cùng lúc cũng trượt ở bước 5 (VMware mở, máy đang được dùng). Cần chạy lại khi máy rảnh.
- **Triển khai 11:04:** host cũ (đang chạy quyền admin) được `--quit`; `Ban phim VietGPT.lnk` trong Startup được thay
  bằng `Viet Keyboard by TD.lnk` trỏ tới exe mới. Host PID 72288 quyền thường,
  `running enabled telex autocorrect hook-ready learning-on`. Đã nhập: protect 42, replace 11, dismiss 3 đúng bằng
  file cũ; review 94/144 vì `auditPersonal` bỏ 50 gợi ý tự động engine hiện tại không còn đưa ra (log
  `personal.imported dropped_reviews=50`). `%LOCALAPPDATA%\VietGPT` giữ nguyên làm bản sao lưu.

## Mã hoá personal.tsv bằng DPAPI — 30/11/2026 17:54 (phiên 13, trước là 89; D-06 đã duyệt)

RULESET: VADS 1.1 @ vads-v1.1 (7d6d2cb23d3b); preflight exit 1 (dự án chưa đăng ký VADS).

- **Code (`9ab23fe`, merge fast-forward từ `feature/dpapi-personal`):** `personal.tsv` có dạng dòng `VietGPT-Personal-DPAPI\t1` cộng blob `CryptProtectData` gắn với tài khoản Windows (entropy cố định, `CRYPTPROTECT_UI_FORBIDDEN`). Native (`personal_store.hpp`) và Python (`vietgpt/personal.py`) dùng chung định dạng. File chữ thường của bản cũ vẫn đọc được và được lưu lại dạng mã hoá ở transaction kế tiếp (host làm việc này qua `Ensure` lúc khởi động). File mã hoá bị hỏng hoặc thuộc tài khoản khác thì báo lỗi và không bị ghi đè. Host admin (readOnly) chỉ đọc, không chuyển đổi file. Link thêm `crypt32`.
- **Giới hạn:** chương trình chạy dưới cùng tài khoản vẫn giải mã được. Exe trước `9ab23fe` không đọc được file đã mã hoá: nó báo sai định dạng, giữ nguyên file và tắt từ điển cá nhân. Muốn quay về bản cũ thì cần chuyển file về chữ thường trước (dùng `vietgpt.personal.unseal_personal`).
- **Bản sao lưu:** `personal.tsv.bak-20261105-205340` và `-205401` được mã hoá tại chỗ; mỗi file chỉ bị thay sau khi giải mã ra đúng từng byte bản gốc, ngày sửa đổi giữ nguyên. Chưa mã hoá: `state\personal.tsv` và zip trong `.cache\backups` ở repo (đã siết quyền ở D-01 của phiên 89).
- **Kiểm thử trên `build-next-13\VietGPT.exe` = `build\VietGPT.exe` SHA256 `bcd312a1f07a5bd7738de4f1f35dfe30404818c20ca11b6a9747a4bf3c92d5bf`:** native 5.688, vendor 19, Python 70 (3 test mới: mã hoá khi lưu, chuyển file chữ thường, file bị sửa không bị ghi đè), TSF 8, personal native/Python 67 (3 kiểm tra mới), log 8 + 18, `test_integration.py` 32 + học 17 + restart 2, `test_personal_focus.py` 6.
- **Triển khai:** bản cũ lưu ở `build-next-13\VietGPT.before-dpapi.exe` (A5D25FE0). Host PID 15840 được mở qua lối tắt Startup, quyền thường, `running enabled telex autocorrect hook-ready learning-on`; `windows.ini` giữ `log_detail=1`. `personal.tsv` thật (4.085 byte) bắt đầu bằng `VietGPT-Personal-DPAPI`, không còn dòng chữ thường. Python đọc ra protect 42, replace 11, review 143, dismiss 3, đúng bằng số log ghi trước khi chuyển (PID 17508).
## test_personal_focus trên BDC2D4FB và A5D25FE0 — 30/11/2026 17:53 (phiên a3, trước là 62; D-04)

Theo yêu cầu người dùng. **Đạt 6/6 trên cả hai**: `build-next-a6\VietGPT.exe` `BDC2D4FB…` (build từ `fea28e2`,
chạy bằng script của `20cd6d1`) và `build\VietGPT.exe` `A5D25FE0…` (chạy bằng script của `15edd74`).
Lần chạy đầu bằng script ở HEAD `9ab23fe` trượt "personal focus fixture was not loaded": Python ở HEAD ghi
`personal.tsv` dạng DPAPI mà exe cũ không đọc được. Đây là lệch phiên bản, không phải lỗi exe. **Với exe cũ phải
chạy script cùng commit** (`git archive <commit> scripts vietgpt data tests`). Fixture nằm trong `.cache`,
không đụng file thật. Host admin PID 25620 được thoát; theo D-07 (người dùng chọn quyền thường), host
được mở lại quyền thường: PID 17508, `running enabled telex autocorrect hook-ready learning-on`.

## Bộ tìm ứng viên native — 30/11/2026 (phiên db, nhánh `feature/candidate-index`, D-02 đến D-05 của người dùng)

**Đã merge và triển khai 15:12 (người dùng duyệt D-05 "merge và thay exe").** `build\VietGPT.exe` SHA256
`a5d25fe00f83b62c86f0c63fffa049d1b2902f3ff0c6d675aee5004c6e206c8d`, build từ worktree sạch tại `538672b`
(gồm a6/D-06 `fea28e2`); bản trước `bdc2d4fb…` lưu ở `build-next-db\VietGPT.before-candidate.exe`. Trên chính
exe này: `test_integration.py` 32 ca + học 17 + restart 2, focus 6, native 5.688. Host PID 66460, quyền thường,
`running enabled telex autocorrect hook-ready learning-on`; `windows.ini` không đổi (`log_detail=1`).
Khôi phục: `build\VietGPT.exe --quit`, chép bản `before-candidate` đè lên, mở lại.

Chi tiết thay đổi: `inferNovel`/`reviewSuggestion` tra chỉ mục symmetric-delete
(`native/candidate_index.hpp`) thay cho duyệt tuyến tính; thêm `Corrector::suggestions(word, k)`.
Hook chỉ đánh dấu token cần review; gợi ý được tính sau callback (`ReviewCompute`). Chi tiết, review
và số đo: `docs/CANDIDATE_ENGINE.md`. Hành vi giống hệt master `16fa31e` trên 64.118 truy vấn.
Kiểm thử: native 5.688, vendor 19, Python 67, TSF 8, personal 64, log 8/18, `test_candidates.py` đạt.
Phím thật: `test_integration.py` 32 ca + học 17 + restart 2, focus 6 (exe nhánh). Host người dùng mở lại
bằng exe cũ, `hook-ready`. Chưa gõ thử trong ứng dụng thật.

## a6/D-06 — watchdog bỏ qua VM đang giữ input — 30/11/2026 (phiên a6, người dùng đã duyệt)

Kết quả đo của a6/D-03: cả 5 lần `hook.reinstall` có tên app (14:41–14:56) đều là `vmware.exe` (`allowed=0`).
Lần có đủ số đo: `keyboard_age_ms=61969 mouse_age_ms=5031 input_age_ms=156 tick_gap_ms=5000`.
Windows vẫn nhận input nhưng cả hai hook đều không thấy, còn luồng UI không nghẽn. Nghĩa là máy ảo
giữ input; hook không chết. `reinstalls_skipped=0` suốt thời gian đó, nên không phải do cửa sổ admin.

- `native/host/telemetry.hpp`: `foregroundPassThrough()`. Watchdog không cài lại hook khi permit vừa tính, đúng
  foreground và cùng epoch, cho biết app không được sửa chữ. Thiếu permit hoặc permit đã cũ thì giữ hành vi cũ.
  Cửa sổ test của host vẫn tính là có sửa chữ (ca 32 của harness). Thêm `reinstalls_skipped_pass_through`
  vào dòng `stats`.
- `native/diagnostics.hpp`: thêm counter `reinstallsSkippedPassThrough`.
- Đánh đổi: nếu hook chết thật lúc đang ở app không sửa chữ, nó được cài lại khi quay về app sửa chữ được
  (≤ 1 nhịp watchdog 5 s).
- Kiểm thử `build-next-a6\VietGPT.exe` BDC2D4FB: self-test 5.294, personal 64, log 8 + 18, unittest 67.
  Harness phím thật trên đúng exe đó (15:08): 32 ca, học 17, restart 2 đều đạt, log không chứa chữ đã gõ.
  Đã triển khai 15:10: `build\VietGPT.exe` BDC2D4FB, host PID 59732, `running ... hook-ready`.
  Bản trước (1FD1B319) lưu ở `build-next-a6\VietGPT.before-fea28e2.exe`.
- **Chưa xác minh khi dùng thật:** chờ một phiên dùng VMware; đạt nếu `reinstalls_skipped_pass_through` tăng
  và không còn dòng `hook.reinstall` nào khi VMware ở foreground.

## Xác nhận harness phím thật trên bản đang chạy — 30/11/2026 14:58 (phiên 62, theo yêu cầu người dùng)

`build\VietGPT.exe` SHA256 `1fd1b3197a623cbb4253620b0e5e9b1499ee2a3dee754875bde1e77ea3ce10d1`
(build từ `16dd5a9`; HEAD lúc chạy `16fa31e` chỉ đổi CI). Thoát host PID 43932, Caps Lock tắt, không có
bộ gõ khác; `scripts/test_integration.py` đạt: **32 ca**, học **17**, restart **2**, log không chứa chữ đã gõ,
mất 25 giây. Mở lại host quyền thường: PID 32412, `running enabled telex autocorrect hook-ready learning-on`,
`log_detail=1` còn hiệu lực. Chưa chạy `test_personal_focus.py`; chưa gõ thử trong ứng dụng thật.

## D-03 — đo nguyên nhân hook bị cài lại — 30/11/2026 (phiên a6, người dùng đã duyệt)

Bối cảnh: `hook_reinstalls` tăng nhanh cả khi foreground chạy quyền thường (phiên f4 thấy 3 lần/3 phút
khi foreground là Orca), nên `foregroundAboveHost()` không giải thích hết. Mỗi lần cài lại xóa từ đang gõ dở.

- `native/host/keyboard_hook.hpp`: `lastKeyboardHookTick`, `lastMouseHookTick`. Ghi `hook.reinstall` cho
  50 lần đầu rồi cứ 10 lần ghi 1 (trước đây chỉ 3 lần đầu).
- `native/host/telemetry.hpp`: `reinstallEvidence()` thêm `keyboard_age_ms`, `mouse_age_ms`, `input_age_ms`,
  `tick_gap_ms`; thêm `process=` (tên exe) chỉ khi `log_detail=1`. Không có chữ đã gõ.
- Đọc kết quả: chỉ một hook im → hook đó chết thật; cả hai im mà `input_age_ms` nhỏ → đầu vào hook không
  thấy (touchpad/bút); `tick_gap_ms` lớn hơn hẳn 5000 → luồng UI của host bị nghẽn.
- Kiểm thử trên `build-next-a6\VietGPT.exe` (worktree): build OK, `--self-test` 5.294, personal 64,
  log 8 + 18 lệnh ghi, unittest 67. **Chưa chạy** `test_integration` (để phiên 62 chạy khi triển khai chung).
- Việc tiếp: sau vài giờ dùng bản mới, đọc các dòng `hook.reinstall` rồi chọn cách sửa.

## Tách host thành module — 30/11/2026 (phiên ea; người dùng đã duyệt làm trên branch `refactor/host-modules`)

Không đổi chức năng. `native/windows_host.cpp` 2.449 dòng → điểm ghép 19 dòng + 22 module trong
`native/host/` (sơ đồ lớp, quy tắc và cách kiểm chứng ở `native/host/README.md`). Vẫn là một
translation unit, nên script build/CMake không cần đổi nguồn.

- Commit 8cd5d42: chép nguyên văn khoảng dòng vào module, đặt tên hằng số (ID, timer, bit mask).
  Exe build `-O2 -g0` trùng từng byte với f2e087e, trừ timestamp PE và GUID PDB.
- Commit tiếp theo: `wWinMain` → `cli.hpp` (`runCommand`) + `app.hpp` (`runHost` gồm các bước có tên);
  gom trùng lặp ở hàng chờ học, balloon trên tray, Backspace của harness; self-test chia
  `checkHostPolicy`/`checkCoreTyping`; `scripts/toolchain.py` dùng chung cho 3 script build;
  `test_activity_log.py` quét cả `native/host/*.hpp`.
- Kiểm thử trên exe cuối: self-test 5.294, Python 67, TSF 8, personal 64, log 8 + 18 lệnh ghi,
  vendor 19, focus 6, `test_integration.py` 32 ca + học 17 + restart 2; 17 lệnh CLI cho kết quả
  giống exe f2e087e. Host của người dùng được thoát khoảng 1 phút để chạy harness rồi mở lại
  lúc 14:42 từ `build\VietGPT.exe` ở ổ D, `running enabled telex autocorrect hook-ready learning-on`.
- Chưa xác minh: gõ thử trong ứng dụng thật trên exe này; CMake/MSVC chưa build.
- **Đã merge và triển khai (người dùng duyệt "merge và thay exe ngay", 14:54):** `master` fast-forward tới
  `16dd5a9` (gồm D-03 của a6). `build\VietGPT.exe` build từ `16dd5a9`, SHA256
  `1fd1b3197a623cbb4253620b0e5e9b1499ee2a3dee754875bde1e77ea3ce10d1`, thay bản `96b22f89…` của mục
  "Triển khai chung"; bản cũ lưu ở `build-next-ea\VietGPT.before-16dd5a9.exe`. Kiểm thử trên exe này:
  native 5.294, vendor 19, Python 67, TSF 8, personal 64, log 8 + 18, focus 6, `test_integration.py`
  32 ca + học 17 + restart 2. Host PID 43932, quyền thường, `running enabled telex autocorrect hook-ready
  learning-on`; log `personal.loaded protect=42 replace=11 review=143 dismiss=3`, không có ERROR.
  Khôi phục: `VietGPT.exe --quit`, chép bản `before-16dd5a9` về `build\VietGPT.exe`, mở lại.

## Rà soát bảo mật — 30/11/2026 (phiên 89; D-01, D-02, D-03 đã duyệt)

Báo cáo đầy đủ nằm trong hội thoại của phiên 89. Đã sửa:

- **Quyền NTFS (D-01):** repo ở ổ D kế thừa `BUILTIN\Users:(RX,W)` từ `D:\`, nên các tài khoản `Gamer` và `CodexSandbox*` ghi được `build\VietGPT.exe` và `.cmd`, đọc được bản sao lưu chứa từ đã gõ. Đã tắt kế thừa và bỏ `Users` trên repo; 7 file do tiến trình admin tạo được đổi chủ về Tien rồi đặt lại quyền qua UAC. Quét lại: 0 file còn `Users`. Sao lưu ACL: `%LOCALAPPDATA%\VietGPT\acl-backup-repo-20261130.txt` (khôi phục: `icacls . /restore <file>` chạy trong thư mục `outputs`). Phần còn lại của `D:\Documents` vẫn cấp quyền ghi cho `Users`; chưa sửa vì nằm ngoài phạm vi đã duyệt.
- **TSF:** `Cai/Go bo go TSF thu nghiem.cmd` gọi `scripts/tsf_register.ps1`. Script chép DLL vào `%ProgramFiles%\VietGPT`, đăng ký từ đó và gỡ đăng ký cũ trỏ vào `build\`. Đã kiểm tra parse và việc từ chối khi không có quyền admin; chưa cài thật.
- **Host admin chỉ đọc:** không ghi log, không import legacy, không ghi `windows.ini` và personal (`PersonalWorker` có `readOnly`; thao tác ghi báo lỗi rõ ràng). Không học tự động. "Mở nhật ký" chỉ hiện thông báo, không gọi `ShellExecuteW`. Bit learning trong `--status` là 0 khi elevated.
- **Biến ghi đè:** `VIETGPT_STATE_DIR`, `VIETGPT_LEGACY_STATE_DIR`, `VIETGPT_PERSONAL_FILE` bị bỏ qua khi integrity >= High (`overrideValue`).
- **Phím injected:** phím có `LLKHF_INJECTED` từ chương trình khác vẫn được gõ nhưng không bao giờ được học (undo, cặp tự sửa, hàng chờ). Harness tích hợp vẫn học như cũ.
- **Loại trừ terminal:** thêm `mintty.exe`, `putty.exe`, `kitty.exe`, `alacritty.exe`, `wezterm-gui.exe`.
- **CI:** `permissions: contents: read`, `persist-credentials: false`. Đã ghim action theo SHA (30/11): `actions/checkout` v4.4.0 `11d5960a…`, `actions/setup-python` v5.6.0 `a26af69b…`, giữ major cũ để không đổi hành vi; đã có v7 nhưng chưa nâng. CI chưa chạy lần nào vì repo chưa push.

Kiểm thử trên `build-next-89\VietGPT.exe` SHA256 `8e79f1d753b1be42b60b99ff6ffcc60e92dfbb0df0dd0f4ecf62654dc01a42f7` (source `windows_host.cpp` `15c2765e…`, gồm cả thay đổi của phiên a6 và 62): build exit 0; native self-test 3.389; vendor 19; Python 67; personal 64; log 8 + 18. Chạy elevated qua UAC thì `--diagnostics` bỏ qua hai biến ghi đè và giữ state ở `%LOCALAPPDATA%\VietGPT`.

Harness phím thật trên cùng binary: `scripts/test_integration.py` 32 ca, học 17 + restart 2, log không chứa chữ đã gõ; `test_personal_focus.py` 6 ca. Đã chép vào `build\VietGPT.exe`; bản trước đó lưu ở `build-next-89\VietGPT.before-89.exe`. Host PID 37176 được mở lại qua lối tắt Startup, quyền thường, `running enabled telex autocorrect hook-ready learning-on` (30/11/2026).

**Triển khai chung (30/11/2026 14:38, người dùng giao phiên 89):** build từ HEAD `f2e087e` (bảo mật 89 + watchdog a6 + refactor/Backspace của 62), `build\VietGPT.exe` SHA256 `96b22f8977795f65479ca1a3dff77fddf49d9db1dcde1a1c6c5d72893fa032cf`. Kiểm thử: native 5.294, vendor 19, Python 67, TSF 8, personal 64, log 8 + 18; `test_integration.py` 32 ca + học 17 + restart 2; `test_personal_focus.py` 6 ca. Lần harness đầu fail ở stage 1 với fixture output rỗng (không có chữ nào tới cửa sổ thử, giống lỗi mất foreground đã gặp trước đây); lần chạy lại ngay sau đó đạt, không sửa gì ở giữa. Bản cũ nằm ở `build-next-89\VietGPT.before-f2e087e.exe`. Host PID 46348 được mở qua lối tắt Startup, quyền thường, `running enabled telex autocorrect hook-ready learning-on`, `windows.ini` có `log_detail=1` (do phiên b1 đặt).

**Chưa xác minh:** ca VS Code terminal và dấu nhắc `sudo`, chạy host elevated thật qua launcher XArena, cài TSF thật.

## Watchdog và polling UIA — 30/11/2026 (phiên a6, quyết định D-01 đã duyệt)

Bằng chứng (log thật PID 46512, chạy từ 26/11): `hook_reinstalls` tăng từ 9 lên 173 trong sáng 30/11,
trong khi `hook_slow=0`. Hook không bị gỡ vì chậm. Giả thuyết "cửa sổ admin ở foreground" **chỉ đúng
một phần**: phiên f4 thấy host PID 52988 cài lại hook 3 lần trong 3 phút khi foreground là Orca, quyền
thường. Nguyên nhân chính chưa rõ. Giả thuyết chưa kiểm: đầu vào mà `GetLastInputInfo` thấy nhưng LL hook
không thấy (touchpad chính xác, bút, cảm ứng), hoặc luồng UI của host bị nghẽn. Từ 21:30 tới 07:30, UIA vẫn quét
2,5 lần/giây (`uia_runs` khoảng 1,05 triệu, so với 49 nghìn phím).
Bench lõi (-O2): chốt từ p95 1,6–3,6 µs, ca nặng nhất `duwowc` 49 µs (trước refactor của phiên 62);
syscall trong hook khoảng 4 µs/phím.

- `windows_host.cpp`: `foregroundAboveHost()`. Watchdog không cài lại hook khi cửa sổ foreground có
  integrity cao hơn host; mỗi lần bỏ qua tăng `reinstalls_skipped` (mới, ở cuối dòng `stats`).
  `WM_WTSSESSION_CHANGE`: khi máy khóa, worker UIA chờ `INFINITE` thay vì 400 ms; mở khóa thì
  `invalidate()`. Đăng ký và hủy qua `WTSRegisterSessionNotification`.
- `diagnostics.hpp`: thêm counter `reinstallsSkipped`. `build_windows.py`, `CMakeLists.txt`: thêm `wtsapi32`.
- Kiểm thử trên `build-next-a6\VietGPT.exe`: build OK, `--self-test` 3.389 đạt, personal 64 đạt, log 8 + 18 đạt.
  **Chưa chạy:** `test_personal_focus`, `test_integration` (cả hai cần thoát host đang dùng), unittest Python
  (không đổi code Python). **Chưa xác minh khi chạy thật:** khóa/mở khóa máy, cửa sổ admin ở foreground.
- Rủi ro mở rộng: `inferNovel`/`reviewSuggestion` quét tuyến tính `novelCandidates` (khoảng 65 từ).
  Phải có chỉ mục (nhóm theo chữ đầu và độ dài, hoặc kiểu SymSpell) trước khi nạp từ điển lớn.

## Refactor hiệu năng lõi và sửa lỗi Backspace (D-02) — 30/11/2026 (phiên 62)

Commit refactor `97d9c9a`, commit sửa lỗi ngay sau. Sao lưu trước khi sửa: `.cache/backups/pre-refactor-2026-11-30/`.
Công cụ đối chiếu và corpus: `.cache/refactor-parity-2026-11-30/`.

- **Refactor, giữ hành vi** (`97d9c9a`). `windows_core.hpp`: `telexDistance` dùng hàng DP trên stack;
  `Corrector` tính sẵn `accentSkeleton` của `novelCandidates`, dựng `syllableRules()` trong constructor
  (không còn dựng lần đầu trong hook); `correct()` chuẩn hoá một lần; `boundary()` dùng lại `correct()`
  khi token không đổi. `personal_store.hpp`: `serializePersonal`, `eraseDismissedFor`. `windows_host.cpp`:
  `hostIntegrity()`, `documentReadOnly`. `correction.py`: `_refresh_personal_words`, `telex_by_skeleton`.
- **Kiểm chứng refactor:** cùng một chương trình build với header 05/11 và header mới, chạy 54.371 token
  (4.445 được sửa, 19.908 có gợi ý) và 36.860 chuỗi phím × 4 chế độ, cộng chuỗi thao tác personal store:
  201.893 dòng giống hệt từng byte. Lõi 3.360 → 840 ms (khoảng 4 lần); `boundary` p95 16,1 → 3,3 µs,
  p99 25 → 5 µs. Đính chính: số "2,2 lần, p95 2,0 → 1,1 µs" ghi trước đó đo trên corpus dính `\r` (CRLF),
  phần lớn token rơi vào nhánh không phải chữ; kết luận "giống hệt" vẫn đúng trên corpus sạch.
- **Lỗi D-02 đã sửa:** `Composition::backspace` gán `raw = word` (chữ đã ghép), rồi `engine.compose(raw)`
  đưa `â`/`đ` vào UniKey như phím: ghép sai chữ và có thể ném `Invalid UTF-8 from engine`, khiến hook gọi
  `failInput()` và tắt bộ gõ. Đường literal có từ 05/11 (phiên f4 xác nhận); log thật 05–30/11 có
  `hook_exceptions=0`, chưa thấy xảy ra khi dùng. Sửa: chụp `UkEngine` khi token chuyển sang literal/code,
  khôi phục khi Backspace đưa `raw` về đúng chỗ bắt đầu; chỗ khác chỉ compose lại khi `raw` là ASCII.
  Bất biến "gõ rồi xoá ngay một ký hiệu literal (`@`, `/`, `\`, `_`, `=`, `<`, `>`, dấu huyền ASCII)
  hoặc một chữ số thì không đổi gì" (chuỗi gốc có thêm một Backspace thường): 3.984.528 ca, 0 sai, 0 ngoại lệ; HEAD trước sửa 178.094 sai, 24.497 ngoại lệ.
  Đối chiếu với HEAD: phần gõ/chốt từ/hoàn tác/gợi ý không đổi dòng nào. Self-test thêm khối hồi quy;
  bản dựng với lõi cũ trượt self-test này.
- **Trên `build-next\`** (SHA256 `CA4C77EF…`, có lẫn thay đổi dở của phiên a6/89 trong cây làm việc):
  vendor 19, Python 67, native 5.294, TSF 8, personal 64, log 8 + 18.
  **Chưa chạy:** `test_personal_focus.py`, `test_integration.py` (cần thoát host, giữ foreground).
  Chưa thay `build\VietGPT.exe` đang chạy. Chưa gõ thử trong ứng dụng thật.
- **D-03 (người dùng chọn A):** chờ phiên a6 và 89 commit xong, rồi triển khai một lần: build, `Kiem tra.cmd`,
  `test_integration.py`, thay `build\VietGPT.exe`, cập nhật hash. Trạng thái: **Implemented** bởi phiên 89
  từ `f2e087e` (gồm `cff8ba4`); xem đoạn "Triển khai chung" trong mục "Rà soát bảo mật".
- Chưa làm (đề xuất): tách `windows_host.cpp` thành module (phiên ea đang thử ở bản sao riêng);
  RAII cho COM; đưa công cụ đối chiếu C++/Python vào `Kiem tra.cmd`; chuỗi balloon của `failInput()`
  báo sai nguyên nhân khi lỗi là ngoại lệ engine.

## Commit Git đầu tiên và lối tắt Startup sang ổ D — 30/11/2026 (phiên f4)

Người dùng duyệt cả hai việc.

- **Git:** commit đầu tiên `1c394176e4de2797ce45daa6840340b4dcac4e68` trên `master`, 104 tệp: 103 tệp
  trùng từng byte với `outputs\Ban phim VietGPT-MVP.zip` (21:01 ngày 05/11; gói có thêm 3 binary) và
  `.gitattributes` `* -text`. Git không đổi kiểu xuống dòng vì `.cmd` cần CRLF và
  `scripts/verify_vendor.py` kiểm SHA256 mã vendor. Bốn tệp phiên 62 đang sửa lấy từ bản sao lưu của
  phiên đó, đã đối chiếu với gói ZIP.
- **Startup:** `Ban phim VietGPT.lnk` trỏ tới `build\VietGPT.exe` ở ổ D, thư mục làm việc `build\`,
  các trường khác giữ nguyên; bản cũ ở `.cache/backups/startup-shortcut-2026-11-30`. Host mở lại qua
  chính lối tắt này lúc 13:56:26: PID 52988, `elevated=0`,
  `running enabled telex autocorrect hook-ready learning-on`. Exe trùng hash ở ổ C đã vào Thùng rác;
  `state\` ở ổ C giữ nguyên.
- **Khi build:** host đang chạy khóa `build\VietGPT.exe`. Build ra chỗ khác bằng `VG_HOST_OUTPUT`, chỉ
  thay exe sau `--quit` rồi mở lại host. Không chép sang ổ C nữa.
- **Lỗi Backspace phiên 62 ghi ở trên:** `raw = word` có từ trước 05/11, nhưng nhánh `wasLiteral` thêm
  ngày 05/11 (sửa `literal` kẹt) cho `engine.compose(raw)` chạy thêm sau khi xóa ký hiệu `@ / \ _ = < > \``.
  Ví dụ `aac` Backspace `@` Backspace `oo` đi đúng nhánh này. Log 05–30/11 (26 lần host chạy thật,
  13 lần quyền admin) không có dòng ERROR và `hook_exceptions=0`, tức lỗi chưa lần nào làm hook ném
  ngoại lệ khi dùng thật; chữ sai thì log không thấy được. **Quyết định D-02** (người dùng duyệt
  30/11): phiên 62 sửa thành bước riêng sau refactor, có test hồi quy; đã chuyển phân tích cho phiên đó.
  Phiên 62 đã sửa và commit `cff8ba4`.
- **Quyết định D-04** (người dùng duyệt 30/11): phiên 89 đưa bản sửa D-02 vào bộ gõ đang dùng. Khi a6 và 89
  xong, build một bản từ cây làm việc, không build từ riêng `cff8ba4` vì sẽ mất các sửa chưa commit của 89.
  Chạy `Kiem tra.cmd`, `test_integration.py`, `test_personal_focus.py`, thay `build\VietGPT.exe`, giữ bản cũ.
  **Đã triển khai** (phiên 89, 14:38): bản build từ commit `f2e087e` (gồm `cff8ba4`), `build\VietGPT.exe` SHA256
  `96B22F89…`, host PID 46348 qua lối tắt Startup. Tôi kiểm tra lại: chạy từ ổ D, `hook-ready`,
  `personal.loaded protect=42 replace=11 review=142 dismiss=3`, log không có ERROR. Test theo phiên 89 đều
  đạt; harness phím thật lần đầu fail ở stage 1 vì mất foreground, chạy lại thì đạt. Bản cũ:
  `build-next-89\VietGPT.before-f2e087e.exe`.
  Số quyết định đang trùng giữa các phiên: D-01 của a6 là watchdog, D-01 của 89 là quyền NTFS; 89 cũng có
  D-02 riêng. Khi nhắc tới quyết định, ghi kèm tên phiên.
- **Watchdog** (phiên a6 đang xử lý, mục trên cùng): host mới PID 52988 cài lại hook 3 lần trong
  3 phút đầu (`lag_ms` 4828, 5125, 20047), trong khi cửa sổ foreground lúc kiểm tra (13:59:30) là Orca,
  không chạy quyền admin. Giả thuyết foreground admin không giải thích được các lần này. Chưa kiểm
  giả thuyết khác: đầu vào mà `GetLastInputInfo` thấy nhưng LL hook không thấy, ví dụ cuộn bằng
  touchpad trong app Chromium/Electron. Bộ đếm của host 26–30/11 lên 176 lúc thoát.

## Rà soát và nâng cấp host 0.3.0 — 05/11/2026

Yêu cầu: rà soát lỗi, trả lời ứng dụng có file log không, đánh giá và nâng cấp.
Mục tổng kết bản 0.3.0; các mục phía trên là việc làm sau đó, phần dưới là lịch sử theo phiên.

**Lỗi đã tìm thấy và sửa** (số đo bằng công cụ gắn với lõi C++, corpus là văn xuôi trong
docs cộng từ thông dụng, không phải đo độc lập trên văn bản người dùng):

| Lỗi | Bằng chứng | Sửa |
|---|---|---|
| Tự đổi từ hợp lệ: `cô→có`, `cửa→của`, `đừng→đúng`, `mời→mới`, `nam→năm` | 85/813 từ đúng (10,4%); 47/55 luật đã học trên state D | Kiểm tra cấu trúc âm tiết, không cần danh sách từ; sau sửa 0/813 |
| Nhánh C++ cho từ ASCII dưới 4 chữ khác Python | `co→có`, `on→ơn`, `tu→từ` chỉ xảy ra ở native | Cùng quy tắc với Python |
| Tiếng Anh thành tiếng Việt do thay một chữ: `tool→tôi`, `hook→hôm` | 12/2.426 từ | Thay chữ không còn là bằng chứng; thêm 7 từ vào English |
| Hàng chờ là nhật ký từ vựng trá hình | 78,1% từ đúng bị xếp vào; 889 hàng, có cả từ nhạy cảm | Chỉ token thực sự đáng ngờ; còn 0,9% |
| Focus của app nền reset từ đang gõ và mất hoàn tác | 55 sự kiện trong 45 giây, đều từ app nền; nguyên nhân khả dĩ của stage 4 chập chờn | Bỏ qua sự kiện không thuộc app foreground |
| Hai bản state lệch nhau | C và D có quyết định trái ngược: `tối`, `tư`, `đề`... | Một store ở `%LOCALAPPDATA%\VietGPT` |
| Enter/Tab không chốt từ | `TEST`+Enter ra `TÉT` | `Composition::finish`, xem mục dưới |
| Không có log; hook bị Windows gỡ thì không ai biết | Không có file nào; `--status` chỉ xem con trỏ hook | Nhật ký metadata, watchdog, cài lại khi thức dậy |
| Sau khi xóa `@`, `/`, `_` từ kế tiếp không có dấu | Đọc code, có test | Tính lại `literal` khi Backspace |
| `leftContext` bị xóa mỗi lần lưu cá nhân | Đọc code | Chỉ xóa khi lựa chọn mới làm mất hiệu lực |
| Replace thất bại nuốt mất phím; key-up bị nuốt sau khi key-down đã đi qua | Đọc code | Cho phím đi qua; xóa cờ `suppressed` |
| `--quit` báo thành công với host admin; bản thứ hai báo sai "phím tắt bị chiếm" | `--status` exit 2 không in gì; đọc code `CreateMutex` | Báo đúng; cho `--status`/`--quit` qua UIPI |
| Harness bị mutex chặn trả rc=0 như đã đạt | Phiên song song gặp | In `already-running`, trả mã 5 |
| Ghi lại file và fsync mỗi từ gõ dù không đổi | `personal.tsv` đổi liên tục khi gõ | Không ghi khi dữ liệu không đổi |
| Ghi personal có thể hỏng khi file chạm giới hạn dung lượng | Đọc code; 889 hàng và còn tăng | Hàng chờ dừng tăng trước giới hạn 16 KiB |
| UIA quét 28 lần/giây cả khi rảnh | 673 giây CPU/8 giờ; 1,40% một luồng khi lấy mẫu | Rảnh: 2,5 lần/giây; 0,29% một luồng khi lấy mẫu 75 giây |
| `Arena.exe` ghi `.sentry-native` vào repo | Launcher `pushd` vào repo rồi `start` | `start /D` thư mục XArena |

Giả thuyết đã kiểm tra và **loại bỏ**: file `personal.tsv` thuộc Administrators không cản
host quyền thường thay file, vì chủ thư mục có quyền xóa. CPU 2,3% một luồng chỉ khoảng 0,08%
toàn máy 28 luồng, nên đây là cải thiện vừa phải, chủ yếu có ích cho laptop và app foreground.

**Nhật ký hoạt động mới:** `%LOCALAPPDATA%\VietGPT\logs\vietgpt.log`, 3 file, mỗi file 512 KiB.
Chỉ metadata, xem bảng trong README. Crash chỉ ghi mã lỗi và địa chỉ, không có minidump.

**Dữ liệu cá nhân, theo lựa chọn của người dùng lúc 20:54:** gộp D rồi C (ngoại lệ thắng cặp
sửa), chuyển cả 63 cặp sửa từ hợp lệ về hàng chờ, xóa 1.161 hàng nhiễu. Kết quả 38 ngoại lệ,
8 cặp lỗi gõ thật, 107 hàng chờ, 3 cặp đã loại; file từ 26 KB còn 2,9 KB. Bản gộp trước khi dọn:
`personal.tsv.bak-20261105-205401`. `state/` ở C và D không đổi. Sao lưu toàn repo và hai state
trước khi nâng cấp: `.cache/backups/pre-upgrade-2026-11-05.zip`.

**Giữ theo quyết định cũ của người dùng:** `suwa → sửa` (rule `sưa → sửa`, đánh đổi `say sưa`
cần Backspace một lần) và không giới hạn số hàng trong hàng chờ.

**Kiểm thử trên binary cuối** SHA256
`640d31d3198db9d0d53da7a8e75ed134cc6e143373eccb8f365d3d006c4d86e9`: `scripts/test_integration.py`
**32 ca** phím thật, học 17 + restart 2, log không chứa chữ đã gõ. `Kiem tra.cmd` exit 0: vendor 19
tệp, Python **67**, native **3.389**, TSF 8, personal **64**, focus 6, log 8 + 18 lệnh ghi. Smoke demo
pass. 31 ca chung đạt 4/4 lần trên hai build ngay trước, stage 4 không còn chập chờn trong các lần
này. Hai lần chạy đầu fail vì harness không lấy được foreground; đã sửa, không tính là đạt.
Benchmark p95: engine 0,002 ms, boundary Python 0,0087 ms, context native 0,001 ms; log thật:
`hook_max_us=1374`, `focus_ignored=19` trong khoảng 3 phút.

**Trạng thái chạy:** host PID 71912 quyền thường từ exe ở ổ D, mở lúc 20:59:51,
`running enabled telex autocorrect hook-ready learning-on`. Exe ở C cùng hash vì lối tắt Startup
vẫn trỏ tới đó; lối tắt không đổi. TSF DLL build lại, chưa cài.

**Chưa xác minh:**
- Chưa gõ thử trong ứng dụng thật trên binary này: Zalo, Chrome, Word, Notepad++, XArena.
- Chưa chạy host quyền admin: `--status`/`--quit` qua UIPI, hiện lại biểu tượng sau khi Explorer
  khởi động lại. Launcher XArena mới chỉ thử cú pháp, chưa mở XArena thật.
- Nhánh cài lại hook đã qua harness; thức dậy sau sleep và Windows gỡ hook thật thì chưa gặp.
- Bộ kiểm tra âm tiết đúng trên corpus trên, chưa có corpus độc lập.

**Giới hạn còn lại:** gõ thiếu dấu không còn tự sửa (`vao`, `voi`) trừ khi người dùng duyệt cặp đó.
Một số âm tiết đúng cấu trúc nhưng không phải từ (`dể`, `ày`) không được coi là lỗi. Chưa có commit Git
đầu tiên. Từ điển 133 từ vẫn nhỏ, gợi ý trong hàng chờ có thể sai.

**Việc tiếp theo đề xuất:** duyệt 107 hàng chờ; gõ thử các app trên; commit đầu tiên khi người dùng
đồng ý; từ điển lớn hơn có giấy phép rõ ràng để gợi ý tốt hơn; chuyển hook sang thread riêng để
cửa sổ quản lý không ảnh hưởng độ trễ phím; DPI awareness cho cửa sổ quản lý.

## Enter/Tab chốt từ — 05/11/2026

- Sửa `native/windows_core.hpp` (`Composition::finish`) và hook trong
  `native/windows_host.cpp`: Enter/Tab khôi phục và tự sửa từ như dấu cách, nhưng
  không giữ hoàn tác và không học. Chữ không đổi thì phím thật đi thẳng; chữ có đổi
  thì nuốt phím, thay chữ rồi phát lại key-down, key-up thật vẫn đi qua.
- Stage 28–31 đã đạt bằng phím thật trong lần nâng cấp 0.3.0 ở trên, gồm `TEST`+Tab.
  Giới hạn Enter/Tab ở mục dưới không còn đúng. TSF preview chưa xử lý Enter/Tab.

## Sửa chữ hoa gõ bằng Shift — 01/11/2026

- Lỗi: giữ Shift gõ `DDI` ra `DDI`, phải gõ `DdI` mới ra `ĐI`. Token toàn chữ hoa
  bị coi là mã và bỏ qua UniKey. Python demo có cùng lỗi ở bước commit.
- Sửa `native/windows_core.hpp`, `vietgpt/session.py`: từ toàn chữ hoa đi qua
  UniKey như Caps Lock; autocorrect vẫn tắt với chữ hoa. `DDI` → `ĐI`,
  `DDUOWCJ` → `ĐƯỢC`, `TOOI` → `TÔI`.
- Vẫn giữ nguyên: token chữ hoa có số/ký hiệu (`VN30`, `AT&T`), `english.json`,
  từ bảo vệ cá nhân và `data/uppercase_codes.json` mới (15 mã trùng Telex hợp lệ:
  `GAS`, `REE`, `VIX`, `USA`, `HOSE`...). Cần `VĨ`/`GÁ` thì dùng Caps Lock hoặc
  gõ phím dấu thường (`VIx`, `GAs`).
- Đo bằng Python session: trước khi có danh sách, 9/100 ticker và 6/42 viết tắt
  bị đổi; sau đó 0. Mẫu tự chọn, chưa phủ mọi mã niêm yết.
- Kiểm thử: Python 55 test OK; `--self-test` **1.941 checks**; TSF self-test 8;
  personal native 35; personal focus 6; vendor 19 tệp; `--integration-test`
  27 ca, 2/2 lần trên binary mới, có `DDI` gửi bằng Shift thật qua hook.
- Giới hạn còn lại:
  - VNI giữ Shift rồi nhả để gõ số (`D9I`) vẫn giữ nguyên vì trùng dạng mã có số.
  - Enter/Tab không qua `boundary()`, nên từ ngoài danh sách chưa được khôi phục:
    `BOOK` + Enter ra `BÔK`, `TEST` + Enter ra `TÉT`. Chữ thường vốn đã như vậy.
    Suy ra từ đọc code hook, chưa chạy thử.
- Lỗi có sẵn, chưa sửa: `--integration-test` stage 4 (Backspace hoàn tác) chập
  chờn; binary cũ `d1a77696…` cũng fail 1/2 lần. Harness cũng fail stage 1 nếu
  Caps Lock đang bật, cần tắt trước khi chạy.
- Chưa thử trong ứng dụng thật như XArena, Zalo, Notepad++. TSF DLL đã build lại,
  chưa cài. Host đã chép và khởi động lại từ bản chạy ở thư mục C;
  SHA256 `5d0b5d66d4a0dc15462f998684dad928b43a51e7c58dd085a309374098b815a3`.

## Sửa Caps Lock — 20/10/2026

- Tái hiện trên bản chạy cũ: Caps Lock + `tooi ` cho `TOOI `, không có dấu.
- Sửa `native/windows_core.hpp` để từ toàn chữ hoa do Caps Lock vẫn qua UniKey;
  giữ chính sách không tự sửa từ toàn chữ hoa và cách xử lý chữ hoa bằng Shift.
- Build host bằng `scripts/build_windows.py`; `VietGPT.exe --self-test` đạt
  **1.928 checks**, gồm ca Telex/VNI với Caps Lock mới.
- Thử trực tiếp trong ô thử Windows của bản build mới: Caps Lock bật,
  `tooi dduowcj ` → `TÔI ĐƯỢC `; tắt Caps Lock, `tooi ` → `tôi `.
- Đã chép cùng binary vào bản chạy ở thư mục `C:\Users\Tien\Documents\Codex\2026-10-06\referenced-chatgpt-conversation-this-is-an\outputs\Bàn phím VietGPT\build`;
  SHA256 hai bản bằng nhau: `d1a77696dba38d46b399326dbc6a627c168514198ab7c4bd06f1c0db3a72a05a`.
- Chưa thử lại Caps Lock trong ứng dụng khác hoặc toàn bộ ma trận tương thích.
  Host ở repo D đã được khởi động lại, PID 93464, `Responding=True`;
  `--status`: `running enabled telex autocorrect hook-ready learning-on`.

Cập nhật: **11/10/2026 (Asia/Saigon)**. Phiên bản: **MVP 0.2 + TSF 0.3-preview**.
Mục đích: giúp chat tiếp theo tiếp tục công việc đã có, không dựng lại từ đầu.

## Trạng thái tổng thể

Đã build engine UniKey thật, host Windows Telex/VNI và TSF 0.3-preview dùng
lại engine/correction native. Host hook vẫn là bản dùng hàng ngày; TSF có
composition/edit session thật nhưng chưa cài/bật và chưa qua ma trận ứng dụng.
Thiếu bằng chứng readonly ở nhánh TextEdit-only đã được sửa theo hướng fail
closed. Xem [ARCHITECTURE_REVIEW](docs/ARCHITECTURE_REVIEW.md).

Đã bổ sung sửa ngữ cảnh trái bước đầu trong hook/Python: `tôi khoogn biết
các chữ...` → `tôi không biết các chữ...`, chỉ bằng rule/prefix đã khai báo
và tối đa 3 từ hợp lệ vừa gõ trong RAM. TSF preview tắt ngữ cảnh mới.
Chi tiết [CONTEXT_CORRECTION](docs/CONTEXT_CORRECTION.md).

Đã thêm học/lưu từ lâu dài cho hook/Python: suy luận bảo thủ lỗi Telex/dấu mới,
tự lưu cặp autocorrect an toàn, hoàn tác và bảng từ nghi ngờ có tối đa 3 từ
ngữ cảnh trái để người dùng duyệt; có tray/manager/CLI; file
`state/personal.tsv` local, không lịch sử câu/phím. Worker ghi ngoài hook,
merge/atomic replace. Chi tiết [PERSONAL_DICTIONARY](docs/PERSONAL_DICTIONARY.md).

Repo nằm tại `outputs/Bàn phím VietGPT` của workspace bàn giao. Có `.git`,
chưa có commit đầu tiên, chưa có remote GitHub; source hiện là untracked.
Thư mục đã có trên đĩa, chưa có xác nhận đăng ký thành Project ở sidebar Codex.

## Đã hoàn thành và xác minh

| Hạng mục | Kết quả |
|---|---|
| Nguồn UniKey | Core từ `fcitx/fcitx5-unikey`, ghim commit `ed9170c35c1a6275d105e03d7f9bc4f674c1469c` |
| Provenance/giấy phép | 19 tệp giữ nguyên; SHA256 pass; GPL/LGPL, notices và source review đã lưu |
| Engine | DLL C ABI x64 dùng UniKey thật, Telex/VNI, lifecycle/session/thread regression |
| Correction | 133 từ, 24 rule một từ; suy luận lỗi mới khi có một ứng viên mạnh; 8 typo/3 đích/57 cặp prefix ngữ cảnh; NFC và bảo vệ token |
| Host Windows | C++ hook/SendInput, tray V nền cam/E nền xanh lá, hotkey, mode, autocorrect, hoàn tác, từ điển cá nhân lưu bền và manager |
| Phân loại ô nhập | Worker UIA chỉ đọc metadata; bỏ qua password, readonly, unknown và process quyền cao hơn |
| Bản chạy | `build/VietGPT.exe`, `build/vietgpt_engine.dll`; Zig 0.13.0, O2, x64; exe subsystem GUI (2) |
| Python harness | **55 tests pass**, gồm **1.307 fixture Telex**, suy luận/hàng chờ, ngữ cảnh/bảo vệ và 17 tests lưu cá nhân |
| Native self-test | **1.925 checks pass**, gồm định vị/focus cửa sổ, hàng chờ/dismiss bền, policy Word/Scintilla, reset/undo và cá nhân |
| Lưu từ native/Python | **35 checks pass**: review/dismiss/cặp file chung, process mới/merge, toggle, lock và lỗi ghi/file hỏng |
| TSF preview | `VietGPT.TSF.dll`; activation/profile/key sink/edit session/composition; **8 smoke checks pass** |
| Windows input harness | Bằng chứng trước: **27 cases pass**; binary hàng chờ cuối chưa tính pass vì cửa sổ test mất foreground |
| Học qua phím thật | Bằng chứng trước: **13 + 2 restart**; binary hàng chờ cuối chưa tính pass vì mất foreground |
| Thử trong Chrome | Chrome 154: thanh địa chỉ, ô Google tab mới/trang kết quả và fixture input/textarea/contenteditable; combobox readonly/password/dropdown chỉ chọn bị từ chối |
| Sửa Zalo PC | Người dùng xác nhận Telex `tooi dduowcj ` → `tôi được ` trong chat thường và lời nhắn Chia sẻ trên 26.10.10 |
| Notepad++ | 8.9.7, UTF-8/INS: Telex/VNI, correction/undo, English, ngữ cảnh, gõ giữa dòng và reset con trỏ đã thử; readonly/OVR bị từ chối |
| Cài đặt | Shortcut Start Menu **Ban phim VietGPT**, target đúng exe trong repo; Startup hiện có và target đúng, giữ lựa chọn hiện tại |
| Bàn giao kiến thức | AGENTS, README, STATUS; yêu cầu, bối cảnh, kế hoạch và báo cáo trong `docs/` |

Kết quả là bằng chứng tại ngày nêu trên, không phải lần tự động chạy lại ở
mỗi chat. Upstream fixture dùng spell-check/restore tắt, các ca MVP khác bật;
chi tiết ở [TEST_REPORT](docs/TEST_REPORT.md). Hash binary và toolchain ở
[build.json](docs/build.json); không thay hash chỉ vì chỉnh tài liệu.

## Trạng thái chạy gần nhất

Host được khởi động từ đúng `build/VietGPT.exe` ở chế độ người dùng thường
lúc **00:35:23 ngày 11/10/2026 (Asia/Saigon)**, PID 41792 và
`Responding=True`. Trạng thái được xác minh ngay sau khi mở:

```text
running enabled telex autocorrect hook-ready learning-on
```

Lần khởi động này không đặt `VIETGPT_PERSONAL_FILE`, nên host dùng file cá
nhân mặc định. Không build lại, không đổi shortcut/autostart và không chạy lại
ma trận kiểm thử ứng dụng trong lần chỉ khởi động này.

Host binary mới được khởi động lại bằng launcher quản trị lúc **14:05:15 ngày
07/10/2026 (Asia/Saigon)**, PID 27180 và `Responding=True`. Tiến trình cũ
quyền cao đã được thay bằng đúng `build/VietGPT.exe` mới; launcher không đặt
`VIETGPT_PERSONAL_FILE`, nên host dùng file cá nhân mặc định. Phiên quyền
thường không đọc được `--status` qua UIPI, vì vậy mode/hook/learning sau lần
khởi động này chưa được xác minh lại bằng status command.

Lần xác minh đầy đủ gần nhất trước thay đổi UI là:

```text
running enabled telex autocorrect hook-ready learning-on
ShortcutExists: true
TargetMatches: true
AutostartEnabled: true
UniKeyRunning: false
```

Dòng trạng thái host được chạy lại sau build; bốn dòng shortcut/autostart/
UniKey là lần xác minh **18:06:03 ngày 06/10/2026**, chưa được chạy lại hôm nay.

Host mới có nhận diện Scintilla, xử lý focus autocomplete và sửa focus manager;
đang chạy quyền quản trị với file cá nhân mặc định. Test học dùng file riêng
trong `.cache`; SHA256 state thật trước/sau không đổi. Startup đã có sẵn tại
lần kiểm tra cuối và trỏ đúng exe; phiên này không tạo/gỡ shortcut Startup.
Đã đóng tab thử Notepad++ đã lưu trong cache, trở lại tab ban đầu `new 15`.
TSF chưa đăng ký/bật; không thử lại Chrome/Zalo/Office hoặc demo Tk. Chat tiếp
nối cần kiểm tra lại process/mode và giữ dữ liệu cá nhân, không suy trạng thái
chạy giữ qua restart máy.

## Giới hạn và vấn đề đã biết

- **Notepad++ có phạm vi giới hạn:** đã thử 8.9.7, UTF-8, chế độ INS và một
  vùng chọn thường. Readonly/OVR, nhiều con trỏ/vùng chọn cột và metadata lỗi
  được cho phím đi qua. Chưa đánh giá plugin, mọi encoding hoặc phiên bản khác.
- **Word:** đã thêm nhận diện hẹp WINWORD/_WwG/Document/TextPattern writable và
  regression fail-closed; chưa có xác nhận gõ foreground trên binary cuối.
  Các ứng dụng Office khác chưa thử. Chrome đã thử thanh địa chỉ, ô Google tab
  mới/trang kết quả và input/textarea/contenteditable local, chưa đánh giá mọi
  loại ô nhập/trang web.
- **TextEdit-only:** đã reject readonly unknown/true và lấy thuộc tính từ
  TextRange; chưa kiểm thử foreground trên provider TextEdit-only thật.
- Host mặc định là hook/SendInput; **TSF preview chưa được đăng ký/bật trong
  Win+Space** và hiện mới hỗ trợ Telex. Host hook vẫn yêu cầu
  Windows layout English US. Không tuyên bố tương thích mọi ứng dụng.
- Native hook có rule một từ/ngữ cảnh trái đã khai báo; **chưa có popup 3 gợi
  ý**, ranking edit distance trong host, mô hình hiểu câu/right-context hoặc
  dự đoán từ tiếp theo. Chữ đã có sẵn quanh con trỏ không được đọc để sửa.
- Dictionary 133 từ còn nhỏ; chưa có corpus độc lập để đo precision/false
  correction thực tế. Tên viết thường/Việt–Anh vẫn có ambiguity; `as` có thể
  thành `á` khi Telex bật.
- Từ cá nhân đã lưu bền cho hook/Python và tự ghi cặp autocorrect an toàn;
  TSF chưa nạp store. Chưa học tần suất mọi từ, sync/import/export riêng
  hoặc per-app settings.
- Có trình cài Inno Setup theo người dùng (D-10, 12/12/2026); **chưa có cập nhật tự
  động hoặc ký số**, chưa thử trên máy sạch. Bản chạy từ repo (`Cai bo go Windows.cmd`)
  vẫn trỏ shortcut tới repo; di chuyển/xóa repo làm shortcut đó mất target.
- CMake/MSVC và GitHub CI chưa chạy; ZIP có binary/source, không kèm compiler.
- Benchmark mới sau warmup: p95 engine 0,0016 ms; correction Python 0,0099 ms,
  ngữ cảnh Python 0,0043 ms và ngữ cảnh native 0,0010 ms. Không tính UIA/
  SendInput/render hoặc khẳng định latency toàn hệ thống.

## Bài học khi tiếp tục kiểm thử Windows

UniKey chạy song song từng làm ca disable cho ra chữ có dấu. Windows từ chối
đóng UniKey elevated; người dùng đã tự thoát và harness sau đó đạt đủ 8 ca.
Cửa sổ test mất foreground hoặc thao tác bị ngắt cũng từng làm kiểm thử dừng.
Phân biệt lỗi điều kiện thử với lỗi engine, ghi kết quả thật và tránh công bố
đã hoàn tất trước khi build/test/cài/bật được xác minh theo phạm vi nhiệm vụ.

## Hướng tiếp theo

Người dùng hỏi cách đạt trải nghiệm đầy đủ Gboard. Các đề xuất đã trao đổi:

1. Đăng ký và thử TSF preview trên desktop có UAC; test composition/con trỏ/
   vùng chọn trong Chrome, Word, chat và Notepad++, giữ fallback an toàn.
2. Mở rộng dictionary/cụm từ/tần suất và corpus lỗi có giấy phép rõ ràng;
   xếp hạng candidate dựa trên lỗi Telex/VNI và edit distance có trọng số.
3. Hiện tối đa 3 gợi ý cạnh con trỏ, chọn bằng phím/chuột, không giành focus;
   từ mơ hồ giữ nguyên cho người dùng chọn.
4. Ngoại lệ/cặp từ riêng đã lưu local; tiếp theo đưa vào TSF, import/export,
   cải thiện Việt–Anh và chế độ theo ứng dụng.
5. Sửa/dự đoán theo vài từ ngữ cảnh bằng thống kê local trước; mô hình nhỏ
   offline là phương án sau khi có số đo lợi ích, chưa là phụ thuộc MVP.
6. Nếu mở rộng toàn bộ tiện ích Gboard: voice, translation, clipboard,
   emoji, bàn phím cảm ứng/gõ vuốt là các module riêng, chưa triển khai.

Ưu tiên đề xuất cho lần phát triển tới: tích hợp Windows ổn định, đưa gợi ý
vào host thật và thử lựa chọn cá nhân trong TSF. Xác định phạm vi cụ thể từ yêu cầu mới;
đo sửa đúng/sửa nhầm/undo và latency trên tập đánh giá độc lập. Không dùng các
ước lượng thời gian trong chat lịch sử làm cam kết hoặc dấu mốc hoàn thành.

## Phiên sửa Zalo — 06/10/2026

- Đã đọc AGENTS/README/STATUS và kiểm tra Git: tiếp tục repo hiện có,
  source vẫn untracked, không ghi đè công việc chat trước.
- Nguyên nhân phân loại đã xác minh ở Zalo PC 26.9.10: composer `richInput`
  là UIA Group writable; host cũ chỉ nhận Edit/Document.
- Thêm `native/input_policy.hpp`: chỉ nhận Group của `Zalo.exe`, framework
  Chrome, ID `richInput`, metadata an toàn đầy đủ và ValuePattern writable.
  Giữ bỏ qua password/readonly/unknown/quyền cao hơn; không đọc Value/Text.
- Worker revalidate HWND focus trước khi công bố permit; thêm
  `--inspect-focus` in cờ metadata. Ô thử được restore kể cả launcher ẩn.
- Đã thoát host trên desktop thật trước build, build exe bằng Zig 0.13.0;
  vendor 19 tệp pass, Python 24 tests pass, native 1.521 checks pass,
  harness foreground 8 ca pass. DLL/engine/dữ liệu không đổi.
- Bản sửa nhận diện composer Zalo 26.9.10: `permitted=1`; đây là kiểm tra
  metadata, chưa thay cho kết quả gõ thực tế. Trong lúc thử, Zalo đổi sang
  26.10.10.3064 và crash lúc 09:41/09:43; Event 1000 ghi lỗi trong Zalo.exe.
  Chưa xác định quan hệ với UIA host/công cụ giao diện. Đã ngừng thao tác UI.
  Sau đó **người dùng gõ tay và xác nhận `tooi dduowcj ` → `tôi được `**.
  Đây là xác nhận Telex trên Zalo 26.10.10, không phải assertion UI tự động;
  chưa thử VNI/correction/undo trực tiếp trong Zalo. Không gửi tin nhắn.
- Trạng thái host xác minh **09:46:13 ngày 06/10/2026**: `running enabled
  telex autocorrect hook-ready` trên desktop thật. Shortcut tồn tại và target
  khớp, autostart tắt, UniKey không chạy. `not-running` trước đó trong
  sandbox là do desktop cô lập. Không đổi layout Windows.
- Chi tiết, lệnh và giới hạn tại `docs/TEST_REPORT.md`; hash tại
  `docs/build.json`. ZIP tạo lại bằng `scripts/package.py` với source/docs
  và exe tương ứng; loại state/cache/Git/dữ liệu cá nhân. Đối chiếu đủ 74
  tệp với repo, CRC ZIP và SHA256 binary khớp manifest.
- Tiếp theo: mở rộng ca Zalo trên bản đang cài (VNI, correction,
  undo, đổi focus), phân biệt crash của provider/công cụ/host nếu tái hiện
  khi người dùng gõ tay. Office, TSF, popup và Notepad++ vẫn chưa hoàn tất.

## Sửa ô lời nhắn Chia sẻ Zalo — 06/10/2026

- Người dùng báo Telex không hoạt động trong bảng Chia sẻ, cung cấp ảnh.
  Metadata đúng ô: Group/Chrome/`richInput` nhưng không có ValuePattern,
  TextPattern hoặc TextEdit. Bản trước yêu cầu ValuePattern nên bỏ qua.
- Nhận diện thêm LegacyIAccessible role Grouping (20), state 1048580
  (Focused + Focusable) cho đúng composer đã biết khi ValuePattern được
  xác nhận không có. Reject readonly/password/unavailable/invisible/offscreen,
  role lạ, thiếu focus/metadata. Không mở rộng sang Group/Pane khác;
  ValuePattern readonly/lỗi luôn ưu tiên reject.
- Chẩn đoán `--inspect-focus` thêm ID ASCII đã lọc, pattern và role/state.
  Chỉ đọc metadata; không đọc Value/Name/Text, clipboard hoặc ghi log gõ.
- Đã thoát host trước build; Zig 0.13.0 x64 pass, native **1.543 checks pass**
  (thêm 22 ca MSAA safety), harness foreground **8 ca pass**.
  Engine/DLL/data không đổi; không chạy lại benchmark hoặc Python vì không
  đổi phần đó, kết quả Python 24 tests ở phiên trước vẫn là bằng chứng trước.
- Metadata composer với bản mới: `value-pattern=0 value-unavailable-known=1
  legacy-known=1 legacy-role=20 legacy-state=1048580 permitted=1`.
- **Người dùng gõ tay trong ô lời nhắn Chia sẻ và xác nhận
  `tooi dduowcj ` → `tôi được `.** Không có assertion đọc giá trị ô nhập;
  không bấm gửi/Chia sẻ, không sửa lời nhắn có sẵn. VNI/correction/undo trong
  Zalo vẫn chưa thử trực tiếp; đã pass trong harness riêng.
- Bản sửa đang bật: `running enabled telex autocorrect hook-ready`, xác minh
  **10:01:12**; UniKey không chạy, autostart tắt. Giữ shortcut và thiết lập.
- Hash exe mới ở `docs/build.json`; cập nhật README/WINDOWS_INTEGRATION và
  TEST_REPORT. Tạo lại ZIP bằng `scripts/package.py`, đối chiếu 74 tệp với
  repo, CRC và hash exe/DLL với manifest.

## Rà soát kiến trúc và tính tương thích — 06/10/2026

- Đã đọc AGENTS/README/STATUS, kiểm tra Git và source engine, bridge,
  composition/correction, policy, worker UIA, hook/SendInput và harness.
  Repo vẫn chưa có commit; giữ source/công việc các phiên trước.
- Kết luận: pipeline dùng UniKey và correction hợp lý cho MVP. Engine
  Telex/VNI không phụ thuộc app. Các sửa Zalo nhận diện cùng editor với
  metadata khác nhau; host hook/UIA vẫn cần ngoại lệ cho một số control.
  Đề xuất TSF làm đường chính để quản lý composition/edit session, giữ
  fallback có giới hạn. Không triển khai TSF hoặc đổi runtime trong phiên.
- Phát hiện nhánh TextEdit-only chưa xác minh readonly riêng; probe C++
  với header thật cho phép khi readonly unknown/true, ValuePattern readonly
  thì reject. Đã ghi hướng sửa, chưa coi bảo vệ readonly là đầy đủ.
- `replace()` dùng buffer RAM và input stream, chưa quản lý document/caret/
  selection qua TSF. Harness 8 ca có nhánh permit trực tiếp cho Edit thuộc
  host, không chứng minh worker cross-process cho mọi editor. Đã sửa câu
  mô tả quá rộng về harness trong PLAN thành phạm vi thực tế và việc cần bổ sung.
- CLI demo `compose 'tooii '` trả `tooii `, khác native correction đã có
  bằng chứng ở harness trước (`tôi `). Cần corpus parity dùng chung trước
  khi thêm backend; khác biệt chưa sửa trong phiên này.
- Chạy lại vendor: **19 tệp pass**; Python: **24 tests pass**, gồm 1.307
  fixture; native self-test: **1.543 checks pass**. Hash exe/DLL khớp
  `docs/build.json`; không build host/DLL, không đổi hash hoặc benchmark.
  Probe chỉ ở `.cache/architecture-review`, không vào gói phân phối.
- Không chạy lại foreground harness, không điều khiển/đọc nội dung app
  chat hoặc gõ vào app khác. Trạng thái desktop thật **10:06:59**:
  `running enabled telex autocorrect hook-ready`; shortcut đúng target,
  autostart tắt, UniKey không chạy. `--status` trong sandbox báo not-running
  do desktop riêng; đã đối chiếu ngoài sandbox, không coi đó là host đã thoát.
- Thêm `docs/ARCHITECTURE_REVIEW.md`, cập nhật README/PLAN/TEST_REPORT/STATUS.
  Tạo lại ZIP source/docs/binary qua `scripts/package.py`; giữ binary đã kiểm
  tra trước. CRC, đủ 75 tệp khớp byte với repo và hash exe/DLL khớp manifest:
  pass. Tiếp theo: siết readonly với regression/foreground tests,
  chuẩn hóa contract/parity rồi triển khai TSF theo ma trận ứng dụng.

## Nâng cấp kiến trúc TSF 0.3-preview — 06/10/2026

- Thêm `native/tsf_service.cpp` và `native/tsf_service.def`. DLL thực hiện COM
  text service, profile Telex, key sink, focus/context, edit session bất đồng
  bộ, TSF composition và undo correction; vẫn dùng UniKey/correction hiện có.
- Thêm build/test/registration scripts, launcher đăng ký và gỡ bằng UAC,
  CMake target/CTest, và đưa DLL/source tương ứng vào gói bàn giao.
- Sửa policy TextEdit-only: chỉ cho nhập khi thuộc tính readonly đọc được và
  bằng false; thêm hai regression unknown/true.
- Xác minh: vendor 19 tệp pass; Python 24 tests pass; native 1.545 checks pass;
  TSF smoke 8 checks pass. Foreground harness lần chạy lại bị dừng vì cửa sổ
  mất focus, không ghi đè bằng chứng 8 cases pass của phiên trước.
- Thử registration không nâng quyền trả `0x80004005`; đã xác nhận không để lại
  COM/profile. Script hiện báo rõ cần Administrator và launcher tự mở UAC.
  Chưa chạy registration roundtrip có UAC, chưa gõ thật qua TSF trong app.
- TSF không được bật mặc định, chưa hỗ trợ VNI/language bar/per-app mode/ký số.
  Host hook đã được khởi động lại và báo `hook-ready` lúc 12:36:53.

## Đổi màu icon V/E — 06/10/2026

- Đã đọc AGENTS/README/STATUS, kiểm tra Git và mã tạo/cập nhật icon trong
  `native/windows_host.cpp`; tiếp tục repo chưa có commit, giữ công việc cũ.
- Icon khay hệ thống: **V nền cam `#EF6C00`**, **E nền xanh lá `#2E7D32`**;
  giữ chữ trắng và kiểu vẽ hiện có. README bổ sung ý nghĩa hai màu.
- Đã xác minh host trên desktop thật, thoát bằng `--quit` và kiểm tra process
  đã dừng trước build. Build Zig 0.13.0 x64 pass; `--self-test` **1.545 checks
  pass**, `--integration-test` trên desktop thật **8 cases pass**.
- Render GDI dùng đúng hàm `makeIcon` và màu trong source ở 32px/16px;
  kiểm tra pixel và ảnh pass. Đây là ảnh render riêng, không phải ảnh chụp
  khay hệ thống. Probe/ảnh nằm trong `.cache/icon-preview`, không vào ZIP.
- Bật lại host mới, kiểm tra `--disable`/`--enable` chuyển English/Việt rồi
  khôi phục **enabled telex autocorrect hook-ready** lúc **13:48:19**.
  Shortcut đúng target, autostart tắt, UniKey không chạy. Không cài/bật TSF.
- Cập nhật hash exe trong `docs/build.json`, báo cáo tại TEST_REPORT và
  tạo lại ZIP bằng `scripts/package.py` với source/docs/binary tương ứng.
  CRC, nội dung gói và hash binary được đối chiếu; state/cache/Git không vào gói.
- Chỉ đổi màu icon, không đổi engine/correction/metadata/SendInput; không
  chạy lại Python, benchmark hoặc ca app khác. Các giới hạn tương thích và
  hướng phát triển trước vẫn giữ nguyên; không còn phần việc cho yêu cầu màu icon.

## Sửa lỗi gõ Chrome — 06/10/2026

- Người dùng báo gõ ra `thửu`. Tái hiện trên thanh địa chỉ Chrome
  **154.0.8037.98**: `thuwr` → `thuử`; input local và engine riêng ra `thử`.
  Đã thấy Chrome bôi chọn đuôi autocomplete sau `thu`; Backspace của host
  chỉ xóa đuôi gợi ý, để lại nguyên âm cũ khi chèn chữ có dấu.
- Nhận diện chính xác omnibox bằng process `chrome.exe`, framework `Chrome`,
  class `OmniboxViewViews`, ID `view_1012`, control Edit và policy writable
  an toàn. Với suffix cần thay, mở rộng vùng chọn ngược bằng Shift+Left rồi
  xóa một lần/chèn Unicode. Không bật strategy này cho mọi ô Chrome;
  textarea/contenteditable vẫn dùng Backspace cũ. Permission và strategy
  được công bố cùng atomic flags; hook không chờ UIA/COM/IPC, không đọc text,
  vùng chọn hay clipboard. Giữ các bảo vệ password/readonly/unknown/quyền cao.
- Đã thoát host và xác minh process dừng trước mỗi lần build. Binary cuối
  Zig 0.13.0 x64/O2: native **1.558 checks pass**, vendor **19 tệp pass**,
  foreground **13 cases pass**. Harness bổ sung selected autocomplete,
  correction/undo và giữ chữ bên phải caret. Lần đầu mất foreground không
  tính pass; lần chạy lại và binary cuối đều đạt 13.
- Chrome bản cuối: `thuwr gox owr ddaay xem cos looix khoong ` →
  `thử gõ ở đây xem có lỗi không `; VNI `to6i d9u7o7c5 ` → `tôi được `;
  `tooii ` → `tôi `, Backspace → `tôii `; English giữ `thuwr test `.
  Gõ ở giữa `abc XYZ` cho `abc thử XYZ`, giữ phần đuôi. Input/textarea/
  contenteditable local đều đạt `thuwr tooi dduowcj ` → `thử tôi được `.
  Metadata readonly/password cho `permitted=0`. Không đổi autocomplete
  Chrome và không nhấn Enter tìm kiếm/gửi chuỗi thử.
- Thêm fixture `tests/fixtures/chrome_input.html`, cập nhật README,
  WINDOWS_INTEGRATION, TEST_REPORT và hash exe trong `docs/build.json`.
  DLL/engine/correction/dữ liệu/upstream không đổi; không chạy lại Python
  hoặc benchmark. Các kết quả trước giữ đúng phạm vi của phiên trước.
- Bàn giao host phiên sạch: **enabled telex autocorrect hook-ready** lúc
  **14:25:08 (Asia/Saigon)**; shortcut đúng target, autostart tắt, UniKey
  không chạy. Tab test riêng đã đóng; không cài/bật TSF. Zalo, Office,
  Notepad++ và các trang/browser khác chưa thử lại trong phiên này.
- Tiếp theo nếu còn lỗi: lấy đúng chuỗi phím/ô nhập để tái hiện; ma trận
  này không chứng minh mọi control/browser đều tương thích. Gói bàn giao
  dùng `scripts/package.py`, loại cache/probe/state/Git và dữ liệu riêng.
- ZIP tạo lại và đối chiếu **84 tệp** với repo: CRC, nội dung source/docs/
  fixture và SHA256 của cả ba binary khớp `docs/build.json`; pass.

## Cách nối lại nhanh

Đọc AGENTS và README; kiểm tra Git, binary và `--status`. Chọn phần việc theo
yêu cầu mới, giữ snapshot upstream và baseline đã pass. Khi thay đổi core,
chạy `Kiem tra.cmd`; khi đổi host chạy thêm harness foreground và ứng dụng
liên quan. Build lại thì đóng bản đang chạy và bàn giao trạng thái mới đã
xác minh. Cập nhật STATUS, báo cáo/hash phù hợp và tạo lại ZIP.

Gói bàn giao: `../Ban phim VietGPT-MVP.zip`; tạo lại bằng
`scripts/package.py`. Gói không chứa state, dữ liệu cá nhân, Git hoặc toolchain.

## Kiểm tra bản xuất Laban Key — 06/10/2026

- Kiểm tra chỉ đọc thư mục Desktop `drive-download-20261006T064621Z-1-001`
  theo yêu cầu người dùng. `rg --files --hidden --no-ignore` xác nhận 3 tệp:
  `labankey_preferences.xml` (71.497 byte), `note_content.txt` (822 byte)
  và `device_config.txt` (43 byte).
- Parse XML bằng PowerShell: 83 mục preference; 8 mục mô tả tài nguyên
  dictionary/emoji/sticker chỉ chứa phiên bản, hash và URL, không chứa dữ liệu
  từ điển thực. `whitelistCorrectionData` tham chiếu
  `while_list_key_correction.dict`; `main_vi_ver4_uppercase_v2` tham chiếu
  `main_vi_ver4_uppercase_ver2.zip`. Các tệp tài nguyên đó không nằm trong
  thư mục được cung cấp; chưa tải hoặc kiểm tra nội dung URL.
- `wrong_special_correction_count=10` là giá trị đếm, không chứa các cặp
  từ sai/từ đúng. Không thấy corpus sửa từ, lịch sử correction hoặc từ điển
  cá nhân trong 3 tệp này. JSON note chứa 4 ghi chú; device config chứa
  độ phân giải và thời điểm. Không đưa ghi chú, thông tin tài khoản hoặc
  token của bản xuất vào repo/gói phân phối.
- Không đổi engine, dữ liệu VietGPT, binary hoặc cài đặt; không chạy lại
  regression/harness vì chỉ kiểm tra bản xuất và cập nhật tài liệu. Trạng thái
  host/cài đặt không xác minh lại trong phiên này; bằng chứng gần nhất vẫn
  là 12:36:53 ngày 06/10/2026 ở phần trạng thái chạy phía trên.
- Nếu muốn khảo sát dữ liệu correction thật, bước tiếp theo là lấy đúng tệp
  tài nguyên được tham chiếu và kiểm tra định dạng/giấy phép trước khi xem
  xét dùng cho VietGPT. Phiên này chưa nhập dữ liệu Laban Key vào bộ gõ.

## Tra cứu lưu trữ/đồng bộ Laban Key — 06/10/2026

- Theo yêu cầu tiếp theo, tra nguồn công khai của nhà phát triển trên
  [Google Play](https://play.google.com/store/apps/details?id=com.vng.inputmethod.labankey&hl=en),
  trang đang ghi lần cập nhật ứng dụng 30/09/2026. Nhà phát triển công bố
  sao lưu/khôi phục cấu hình qua Google Drive, thu thập thống kê sử dụng;
  ngoài phạm vi đó không thu thập nội dung nhập. Mục Data safety khai báo
  hoạt động trong ứng dụng, thông tin/hiệu suất và mã nhận dạng thiết bị.
- Đối chiếu XML local: có `has-newly-flushed-to-disk=true`, timestamp flush
  và các descriptor dictionary. Đây là dấu hiệu có dữ liệu lưu local;
  chưa xác định tệp chứa từ đã học hoặc các lần sửa của cá nhân. URL trong
  descriptor chỉ định tài nguyên tải về, không chứng minh upload nội dung gõ.
- Chưa có bằng chứng lịch sử các cặp sửa từ được gửi lên server Laban Key,
  cũng chưa xác nhận từ đã học có thuộc bản sao lưu Drive. Không suy từ
  việc bản xuất thiếu dictionary thành dữ liệu chỉ nằm trên server.
- Đây là đối chiếu bản xuất và công bố của nhà phát triển, chưa phải kiểm
  chứng APK/storage/lưu lượng mạng trên điện thoại. Liên kết privacy Android
  từ Google Play hiện chuyển về trang chủ; không dùng policy iOS để kết luận
  cho Android. Muốn xác minh sâu cần đúng phiên bản và dữ liệu ứng dụng hoặc
  thử nghiệm mạng có kiểm soát với chuỗi thử do người dùng lựa chọn.
- Chỉ cập nhật tài liệu; không đổi code/dữ liệu/binary/cài đặt, không chạy
  regression và không xác minh lại host. Gói bàn giao được tạo lại để chứa
  ghi chú này, không chứa bản xuất Laban Key hoặc dữ liệu cá nhân.

## Sửa ô Google không chuyển dấu — 06/10/2026

- Ảnh tiếp theo chỉ ô Google giữa tab mới và ô tìm kiếm ở đầu trang kết quả,
  khác omnibox native đã sửa. Tái hiện `thuwr owr ddaay ` giữ nguyên ở tab
  mới. UIA báo ComboBox (`50003`), không phải Edit/Document nên host bỏ qua.
- Bổ sung phân loại combobox nhập văn bản bằng TextEditPattern cùng
  ValuePattern xác nhận IsReadOnly=false, vẫn yêu cầu metadata focus/process/
  enabled/password an toàn. Không hardcode ID Google để cho phép; chỉ ID
  diagnostic của hai ô đã quan sát là `input` và `ti6dpd`.
- Phép thử phát hiện Chrome báo ValuePattern writable cả trên `<select>`
  chỉ chọn. Đã siết yêu cầu TextEditPattern trước bàn giao; fixture readonly,
  password và dropdown chỉ chọn đều `permitted=0` trên binary cuối. Thiếu
  ValuePattern/readonly hoặc chỉ có TextEdit/MSAA cũng không cho phép combobox.
- UIA chỉ chạy trên worker và đọc metadata, không đọc text/value/clipboard.
  Combobox dùng Unicode delta thông thường, không dùng strategy vùng chọn
  của omnibox native. Engine, correction, dictionary và source vendor không đổi.
- Binary cuối: Zig 0.13.0 x64/O2; **1.571 native checks**, **19 vendor files**,
  harness foreground **13 cases** đều pass. Thêm 13 regression policy và
  input/textarea combobox cùng ô bảo vệ vào fixture Chrome local.
- Gõ phím riêng lẻ trên Chrome 154 bản cuối: tab mới `thuwr owr ddaay ` →
  `thử ở đây `; đầu trang kết quả `sao laji khoong gox dduowcj owr ddaay ` →
  `sao lại không gõ được ở đây `. Ô trang kết quả qua VNI, correction/undo
  và English; input/textarea combobox local qua Telex. Chi tiết TEST_REPORT.
- Dùng tab thử riêng; không submit chuỗi tìm kiếm thử. Đã đóng đúng tab thử,
  giữ nguyên draft/tab gốc của người dùng. Restart host xóa ngoại lệ undo;
  lúc **14:52:37**: enabled Telex/autocorrect/hook-ready. Shortcut đúng target,
  autostart tắt, không UniKey. TSF chưa cài/bật; không thử lại Zalo/Office.
- Hash host mới ở `docs/build.json`; ZIP được tạo lại và xác minh CRC/byte/
  ba hash binary. Không chạy lại Python/benchmark vì lõi/dữ liệu không đổi.
  Các provider combobox thiếu bằng chứng sẽ pass-through; chưa đánh giá mọi
  combobox Windows hay mọi trang web. Việc tiếp theo là mở rộng ma trận ứng
  dụng theo yêu cầu và tiếp tục hướng TSF preview đã ghi ở trên.

## Phát triển sửa lỗi theo ngữ cảnh trái — 06/10/2026

- Đã đọc AGENTS/README/STATUS, rà engine/correction/session/host/TSF, data,
  generator/build/harness. Git vẫn chưa có commit/remote; giữ source hiện có.
- Thêm `data/context_rules.json`, loader/schema `vietgpt/context.py`, lookup
  typo/prefix ở Python/C++: 8 typo/3 đích/57 cặp prefix; dictionary thành 133
  từ. Dữ liệu soạn thủ công GPL-2.0-or-later, không corpus/AI/API/telemetry.
- Hook giữ tối đa 3 từ hợp lệ tự gõ trong RAM; reset khi focus/cursor/mode/
  edit/shortcut/punctuation. Không đọc nội dung app/clipboard hoặc đổi policy
  password/readonly/unknown/elevated và strategy SendInput/Chrome omnibox.
- `tooi khoogn bieets cacs chuwx...` → `tôi không biết các chữ...`.
  Thiếu/xung đột ngữ cảnh giữ nguyên; gợi ý ở Python, chưa có popup native.
  Thêm `correct-text`, `correct --context`, demo câu Unicode và sửa parity
  `tooii` trước UniKey restore. Undo khôi phục token trước autocorrect
  (`khôgn `), nhớ ngoại lệ trong phiên và ngắt ngữ cảnh. TSF tắt ngữ cảnh mới.
- Thoát/xác minh host dừng trên desktop thật trước build exe/TSF Zig 0.13.0
  O2/x64; DLL adapter/vendor không đổi. Hash ở build.json; bảng sinh tái tạo
  cùng byte. **19 vendor files, 36 Python tests, 1.852 native checks, 8 TSF
  smoke checks và 26 foreground cases pass**. Tk smoke pass, height 642px.
  Có 15 ca phím chung Python/native, 16 ca Unicode, conflict/protection/NFC/
  boundary/undo/backspace/reset/bounded RAM/schema. `Kiem tra.cmd` pass.
- Lần harness đầu mất foreground, không tính pass; lần sau computer-use chỉ
  kích hoạt fixture riêng, đạt đủ 26 ca. Không thử/gửi nội dung app khác.
- Benchmark p95 ngữ cảnh native 0,0002ms, Python 0,0024ms sau warmup;
  không thay latency ứng dụng. Host bật lại **15:20:32**, Telex/autocorrect/
  hook-ready; shortcut đúng, autostart tắt, UniKey không chạy. Ngoại lệ fixture
  đã xóa qua restart. Không đóng demo cũ hoặc cài/bật TSF.
- Cập nhật hướng dẫn/yêu cầu/kế hoạch/báo cáo; ZIP tạo lại với source/docs/
  binary tương ứng; CRC, 89 tệp khớp byte với repo và ba SHA256 binary khớp
  manifest đều pass. Chi tiết tại CONTEXT_CORRECTION và TEST_REPORT.
- Tiếp theo: corpus độc lập và lỗi/cụm mới, popup cho ca mơ hồ; thử caret/
  focus/selection TSF trước khi bật ngữ cảnh. Chưa có right-context, sửa chữ
  có sẵn quanh con trỏ, mô hình hiểu câu, dự đoán từ hoặc mức tương đương Gboard.

## Học và lưu từ lâu dài — 06/10/2026

- Theo yêu cầu mới, thêm `native/personal_store.hpp` và `vietgpt/personal.py`:
  UTF-8 TSV version 1 dùng chung, tối đa 1.024 mục/128 KiB, NFC, byte lock
  giữa process, nạp mới nhất/gộp và flush/thay file nguyên tử. File hỏng hoặc
  lỗi ghi giữ bản cũ. Không thay source vendored hay dữ liệu JSON phân phối.
- Hook tự nhớ token Unicode đã hoàn tác thành công khi học bật, không ghi
  câu/phím/ngữ cảnh/app/clipboard. Queue/snapshot RAM trong callback; I/O và
  lock chỉ trên worker. Nạp lại ngoài hook mỗi 2 giây; thoát flush lựa chọn.
- Tray có công tắc học và manager xem/thêm cặp sửa, giữ từ, xóa mục. CLI native
  và Python, demo Tk dùng chung file local; pair/target cá nhân có bảo vệ và
  ưu tiên rõ ràng. Không tự học mọi từ lạ/tần suất, không AI hoặc cloud.
  TSF preview chưa nạp personal store; English/name/code/password policy giữ.
- Thoát và xác minh host dừng trước build cuối Zig 0.13.0/O2/x64. Một lần
  build trong sandbox báo AccessDenied, không tính pass; build ngoài sandbox
  với cache `.cache/zig` pass. Adapter DLL/upstream không đổi. Hash exe/TSF
  mới và số checks tại build.json; CMake/CI chỉ thêm scaffold, chưa chạy.
- `Kiem tra.cmd` bản cuối pass: **19 vendor files, 48 Python tests, 1.867
  native checks, 8 TSF smoke checks và 28 native/Python persistence checks**.
  Gồm restart/process mới, toggle mới nhất, concurrent merge, lỗi atomic
  write, file hỏng không bị ghi đè, giới hạn và correction không I/O.
- Binary cuối: harness foreground thường **26 cases pass**; harness học
  file mới **10 checks pass**, process kế tiếp cùng file **2 restart checks
  pass**. Mất foreground của một lần đầu không tính pass; thêm `--wait-start`
  /`--start-integration` để bắt đầu sau khi computer-use đã kích hoạt fixture.
  Fixture/state thử đều dưới `.cache`, không vào từ điển cá nhân thật.
- Manager native: quan sát bố cục và accessibility, sửa nhãn source/target
  và đường dẫn dài thành ô readonly có thể chọn/copy; nhập `biztt → biết`
  trong file fixture, bấm lưu, file và UI đều báo 3 mục. Tk smoke ẩn pass,
  content 675px; callback lưu pair/giữ từ, đường dẫn readonly và bố cục manager
  không tràn. Không đóng demo cũ đang giữ DLL; không thử lại app khác.
- Benchmark đã đo lại: p95 engine 0,0016ms; boundary Python 0,0099ms; context
  Python 0,0043ms/native 0,0010ms. Warm core, chưa đo dictionary cá nhân đầy
  1.024 mục hoặc latency worker/ứng dụng; không suy chất lượng ngôn ngữ.
- Bàn giao **16:05:21**: enabled Telex/autocorrect/hook-ready/learning-on;
  shortcut đúng, autostart tắt, UniKey không chạy. File mặc định mới tạo với
  learning bật, 0 mục. README/AGENTS và PERSONAL_DICTIONARY cập nhật cách dùng,
  phạm vi lưu và lỗi. Các giới hạn TSF/popup/corpus/per-app/installer còn đó.
- Tạo lại ZIP bằng package.py, kiểm tra CRC, nội dung source/docs/binary và
  hash manifest; loại state/cache/Git/compiler. **94 tệp khớp byte với repo,
  CRC và ba SHA256 binary khớp manifest: pass**.
- Tiếp theo: kiểm thử lựa chọn cá nhân trong app đang dùng theo lỗi thực tế,
  đưa store vào TSF sau kiểm thử vòng đời, import/export và popup gợi ý.

## Sửa Notepad++ — 06/10/2026

- Tái hiện trên 8.9.7.0: UIA editor Pane bị bỏ qua, `tooi dduowcj ` giữ
  nguyên. Host đang enabled/Telex/hook-ready; không có UniKey chạy song song.
- Nhận diện riêng process Notepad++, HWND focus class Scintilla khớp UIA
  NativeWindowHandle, metadata password/focus/enabled/process an toàn. Worker
  hỏi các GET scalar readonly/selection/mode bằng SendMessageTimeout 40ms;
  timeout/unknown/readonly/OVR/multiple/rectangular selection đều pass-through.
  Không đọc text/value/clipboard, không IPC/COM trong keyboard callback.
- Sửa thêm sự kiện focus của autocomplete: ListBox item từng reset từ đang
  gõ dù keyboard focus vẫn ở editor. Chỉ giữ composition với ListBox/ListBoxX
  cùng UI thread/frame với editor đã phân loại, permit mới, epoch/foreground/
  HWND focus không đổi. Giữ reset cho focus thật, con trỏ, menu/shortcut.
- Thoát/xác minh process dừng trước mỗi build; bản cuối Zig 0.13.0/O2/x64.
  Kiem tra.cmd pass: 19 vendor files, 48 Python tests, 1.892 native checks,
  8 TSF smoke checks, 28 persistence checks. Có thêm 16 regression policy
  Scintilla và 9 checks popup Win32 ẩn/owner promotion/negative identity.
  Foreground harness bản cuối đạt 26 cases; DLL/TSF/data/vendor không đổi.
- 8 ca gõ trên binary cuối với autocomplete bật: Telex, VNI, correction,
  undo, English, ngữ cảnh, chèn giữa dòng và reset sau Left/Right. Readonly
  native báo permitted=0 và gõ thử không đổi nội dung; trở lại writable báo
  permitted=1. OVR báo permitted=0, đã khôi phục INS. Chi tiết TEST_REPORT.
- Test học chỉ dùng `.cache/notepad-plus-test/personal.tsv`; có `protect tôii`
  sau undo. SHA256 state thật trước/sau không đổi. Tab kết quả thử lưu dưới
  cache rồi đóng, trở lại `new 15`; không sửa tài liệu gốc của người dùng.
- Bàn giao 18:06:03 (Asia/Saigon): enabled Telex/autocorrect/hook-ready/
  learning-on, file cá nhân mặc định; shortcut Start Menu đúng, UniKey không
  chạy. Startup đã có sẵn và target đúng; giữ trạng thái này, không bật/tắt
  autostart trong phiên. TSF chưa cài/bật. Không thử lại Chrome/Zalo/Office.
- Cập nhật README/AGENTS/WINDOWS_INTEGRATION/ARCHITECTURE_REVIEW, manifest hash
  và tạo lại ZIP bằng package.py. Phạm vi Notepad++ mới chỉ 8.9.7/UTF-8/INS;
  chưa xác minh plugin, mọi encoding, multiple/column input hoặc mọi phiên bản.
- Tiếp theo: mở rộng ca theo lỗi thực tế; thử TSF composition/caret/focus
  trước khi coi TSF hỗ trợ Notepad++. Benchmark core không chạy lại vì engine/
  correction/data không đổi; chưa có số đo latency UIA/SendInput trong app.
- ZIP cuối đã kiểm tra CRC, đủ 94 tệp khớp byte với repo và ba SHA256 binary
  khớp manifest; không state/cache/compiler/Git hoặc dữ liệu cá nhân.

## Kiểm tra XArena — 06/10/2026

- Ảnh người dùng tại phòng đấu XArena cho thấy ô chat giữ nguyên chuỗi Telex
  `thuwr treen`, chưa tạo `thử trên`; vì vậy chưa thể coi XArena là tương thích.
- Probe đầu lúc 18:13:32 thực ra bắt vào Codex sau khi người dùng quay lại gửi
  ảnh, không phải XArena; kết luận metadata `permitted=1` từ probe đó đã được
  loại bỏ. Bộ đo nền chờ đúng process ghi nhận XArena lúc 18:47:25: process
  `Arena`, foreground `FLUTTER_RUNNER_WIN32_WINDOW`, focus `FLUTTERVIEW`,
  layout `0x04090409`, nhưng `safe-window=0`, `permitted=0`, host-policy=30.
- Xác minh token: `Arena.exe` ở `C:\Program Files\XArena\Arena.exe`, chữ ký EV
  hợp lệ của CONG TY TNHH X ARENA, manifest `requireAdministrator`, integrity
  high RID 12288; VietGPT quyền thường medium RID 8192. Đây là bảo vệ UIPI/
  higher-integrity dự kiến, không phải lỗi Telex hoặc layout.
- Sau khi người dùng chấp nhận UAC, VietGPT chạy high RID 12288 và người dùng
  xác nhận trực tiếp `tooi dduowcj ` → `tôi được ` trong ô chat XArena 9.4.
  Không nhấn Enter trong lần xác minh cuối; không đọc nội dung ô qua UIA.
- Thêm `Bat bo go XArena (Admin).cmd`: chỉ theo lựa chọn người dùng, dừng host
  cũ rồi mở đúng binary quyền quản trị; không autostart/service, không nới
  policy higher-integrity. Sau XArena phải thoát bằng Ctrl+Shift+F12/menu khay
  rồi mở host thường. Binary/engine/data không đổi; cần kiểm tra launcher sau
  khi thoát phiên high hiện tại trước khi coi luồng restart tự động đã pass.
- Kiểm tra tĩnh launcher: binary tồn tại, nhánh phát hiện phiên hiện tại trả
  non-admin như dự kiến; chưa kích hoạt lại UAC để không làm gián đoạn host high
  đang gõ được trong XArena. Tạo lại ZIP: CRC pass, 95 tệp, có launcher mới;
  README/STATUS/TEST_REPORT trong gói khớp byte với repo.
- Theo yêu cầu tiếp theo, thêm `Mo VietGPT va XArena.cmd`: tự yêu cầu UAC,
  dừng host cũ, chờ host quyền cao khởi động thành công rồi mới mở XArena;
  tìm `Arena.exe` trong Program Files và Program Files (x86), báo lỗi thay vì
  mở game không có bộ gõ. Không đổi binary, autostart, registry hoặc service.
- Kiểm tra tĩnh pass: đường dẫn cài hiện tại và binary VietGPT đều tồn tại,
  nhánh phiên hiện tại nhận đúng non-admin; không chạy end-to-end để giữ host
  high đang hoạt động. ZIP tạo lại: CRC pass, 96 tệp, có cả hai launcher
  XArena và không chứa `.cache`.

## Bật học local an toàn — 06/10/2026

- Theo yêu cầu học từ nhanh hơn, đã chạy `VietGPT.exe --learning-on` và
  xác minh `state/personal.tsv` có `learning\t1` lúc **19:16:32**
  (Asia/Saigon); process VietGPT đang chạy.
- Không bật keylogger hoặc lưu lịch sử câu/phím. Cơ chế giữ nguyên
  phạm vi: chỉ lưu token khi người dùng Backspace hoàn tác một lần tự
  sửa, hoặc cặp từ/ngoại lệ do người dùng chủ động nhập; không lưu
  thời điểm, tên ứng dụng, surrounding text, clipboard hay gửi mạng.
- Không đổi source/binary/engine/data và không chạy lại regression; thay
  đổi duy nhất ngoài tài liệu là công tắc trong file cá nhân local.

## Sửa nhận diện Microsoft Word — 06/10/2026

- Ảnh người dùng cho thấy Word giữ nguyên chuỗi Telex. Lúc kiểm tra,
  `WINWORD.EXE` đang mở nhưng VietGPT không chạy; đã bật lại host và đồng thời
  xác nhận policy cũ từ chối các phần tử focus custom của Word.
- Thêm nhận diện fail-closed cho editor Word: đúng `WINWORD.EXE`, HWND focus
  class `_WwG`, ancestor UIA Document cùng process, TextPattern tồn tại và
  DocumentRange báo readonly=false. Màn hình Start `NetUIHWND`, password,
  readonly, sai process/class/document hoặc metadata thiếu vẫn pass-through.
- Mở rộng `--inspect-focus` bằng control type, class focus và chuỗi ancestor
  chỉ chứa metadata; không đọc name/value/document text hay clipboard.
- Build Zig 0.13.0/O2/x64 pass. `Kiem tra.cmd`: **19 vendor files, 50 Python
  tests, 1.906 native checks, 8 TSF smoke checks, 28 persistence checks**.
  Harness chung mất foreground nên không tính pass; bằng chứng 26 ca trước
  không bị ghi đè. Computer-use không trả native window nên chưa có xác nhận
  gõ foreground Word trên binary cuối.
- Host cuối được bật với file cá nhân mặc định; lúc **19:32:44** báo `running
  enabled telex autocorrect hook-ready learning-on`, không có UniKey chạy.
  Source/docs/binary được đóng gói lại; ZIP có 103 tệp, không state/cache/Git.

## Tự động lưu cặp sửa/ngoại lệ — 06/10/2026

- Khi công tắc học bật, hook Windows và `TypingSession` Python tự lưu đúng
  cặp token trước/sau một autocorrect đã thực sự áp dụng. Backspace
  hoàn tác thay cặp bằng ngoại lệ giữ nguyên. Tắt học chặn cả hai loại ghi.
- Chỉ ghi cặp nếu cùng correction đúng khi không có ngữ cảnh, tránh biến
  rule context-only thành cặp cá nhân vô điều kiện. Vẫn không lưu câu,
  chuỗi phím, app, thời điểm, clipboard hay surrounding text; hook chỉ xếp
  mutation và worker thực hiện lock/I/O.
- UI tray/manager/demo đổi nhãn thành **Tự lưu cặp sửa/ngoại lệ**;
  giữ file `VietGPT-Personal\t1` tương thích và CLI cũ.
- Build host bằng Zig 0.13.0/O2/x64 sau khi xác minh process cũ đã dừng.
  `Kiem tra.cmd`: 19 vendor files, **50 Python tests**, **1.906 native checks**,
  8 TSF smoke checks và 28 persistence checks pass. Harness học foreground
  trên fixture `.cache`: **11 checks pass**; process thứ hai: **2 restart checks pass**.
- Binary SHA256 mới ghi trong `docs/build.json`; engine DLL/TSF/data không đổi.
  Chưa chạy lại 26-case foreground harness thường, benchmark hay ma trận app.
- Sau fix thứ tự worker để pair đến muộn không xóa ngoại lệ undo mới
  hơn, ba lần thử lại harness foreground trên binary cuối đều mất focus
  và bị loại; không ghi đè bằng chứng 11+2 pass trước fix một dòng này.
- Bật lại host bản mới bằng launcher chính với file cá nhân mặc định;
  xác minh lại binary cuối lúc **19:36:04**
  (Asia/Saigon): `running enabled telex autocorrect hook-ready learning-on`,
  file giữ `VietGPT-Personal\t1` và `learning\t1`.
- Tạo lại ZIP: **103 tệp**, CRC/docs và ba hash binary khớp manifest;
  loại `state`, `.cache`, Git và dữ liệu cá nhân.

## Chẩn đoán “học từ không hoạt động” — 07/10/2026

- Ảnh người dùng cho thấy `neesuu`, `looixi`, `suwa` không được đổi
  thành `nếu`, `lỗi`, `sửa`. Trạng thái lúc **07:35:50** (Asia/Saigon)
  là `running enabled telex autocorrect hook-ready learning-on`; file cá
  nhân cũng có `learning\t1`, 1 pair và 0 protect. Không phải do toggle tắt.
- Reproduce bằng `VIETGPT_PERSONAL_FILE` fixture: input ảnh cho
  `neesuu looixi sưa`; corrector phân loại cả ba raw token là
  `unknown-latin`, giữ nguyên, không suggestion. Telex chuẩn
  `neeus looix suwra` cho `nếu lỗi sửa`.
- Nguyên nhân: auto-learning hiện chỉ lưu cặp trước/sau khi corrector
  đã biết và áp dụng correction. Nó không suy ra target cho typo mới,
  không quan sát edit sau đó và không đọc câu quanh con trỏ. Vì không có
  correction nên không có pair để tự lưu.
- Không đổi source/binary/state thật và không chạy regression. README và
  PERSONAL_DICTIONARY được làm rõ giới hạn; các pair trên có thể
  thêm tường minh nếu người dùng muốn.

## Suy luận lỗi mới và tự lưu — 07/10/2026

- Đã thêm bộ suy luận local chung cho Python và host native. Khi learning bật,
  lỗi Telex/dấu mới chỉ tự sửa nếu target dictionary có tần suất tối thiểu,
  khoảng cách nhỏ, bằng chứng mạnh và đúng một ứng viên tốt nhất. Ví dụ đầu vào
  `neesuu looixi suwa ` nay thành `nếu lỗi sửa ` ngay lần đầu.
- Cặp thực tế sau composition được xếp vào worker và lưu trong
  `state/personal.tsv`; restart dùng lại cặp. Backspace hoàn tác vẫn chuyển
  thành ngoại lệ. Learning-off tắt suy luận mới; rule/cặp đã xác nhận vẫn hoạt động.
- Bảo vệ có trước suy luận: English/tên/code/từ hợp lệ và ca mơ hồ giữ nguyên;
  regression có `need`, `news`, `nguoif`, `lan`, `book`. Rule chỉ đúng nhờ
  ngữ cảnh không bị biến thành cặp vô điều kiện. Không đọc document/clipboard,
  không lưu câu, lịch sử phím, app hoặc thời điểm. TSF preview tắt suy luận mới.
- Build Zig 0.13.0/O2/x64 pass. `Kiem tra.cmd`: **19 vendor files, 53 Python
  tests, 1.915 native checks, 8 TSF checks, 28 persistence checks**. Harness
  foreground thường **27 cases pass**; harness học fixture `.cache` **13 checks**
  và process restart **2 checks** pass. Dữ liệu cá nhân thật không dùng trong test.
- Benchmark sau warmup: p95 engine **0,0017ms**, boundary Python **0,0069ms**,
  context Python **0,0044ms**, context native **0,0010ms**; không đại diện
  latency UIA/hook/SendInput hay precision ngoài corpus.
- Hash binary cuối ghi trong `docs/build.json`. Host bản mới đã bật lại bằng
  file cá nhân mặc định lúc **07:45:52** và báo `running enabled telex
  autocorrect hook-ready learning-on`. ZIP bàn giao được tạo lại, CRC pass,
  không chứa `state`, `.cache`, Git hoặc dữ liệu cá nhân.

## Bảng từ nghi ngờ có ngữ cảnh — 07/10/2026

- Đã thêm hàng chờ local chung cho host Windows và Python. Token không được
  tự sửa nhưng có gợi ý dictionary sẽ được lưu cùng gợi ý đầu và tối đa 3 từ
  ngữ cảnh trái do VietGPT vừa gõ. Mỗi source giữ một hàng mới nhất, không có
  giới hạn riêng theo số hàng.
- Cửa sổ **Từ điển cá nhân** có bảng `Từ gõ / Gợi ý / Ngữ cảnh trái`.
  Chọn hàng sẽ điền sẵn source/target; người dùng có thể sửa target rồi
  **Cho phép học cặp này**, giữ nguyên hoặc bỏ khỏi bảng. Phê duyệt/giữ nguyên
  xóa hàng chờ tương ứng. Demo Tk có bảng Treeview cùng hành vi.
- Không đọc nội dung có sẵn trong app, văn bản bên phải, UIA value hay
  clipboard; không lưu toàn câu, tên app hoặc thời điểm. Hook chỉ tính gợi ý
  từ bảng RAM và xếp mutation; worker thực hiện lock/I/O. Learning-off chặn
  tạo hàng mới. TSF preview vẫn không nạp personal store.
- Xác minh pass: **55 Python tests, 1.919 native checks, 8 TSF checks và 33
  persistence checks**. Benchmark p95: engine 0,0017ms, boundary 0,0069ms,
  context Python 0,0044ms, context native 0,0010ms. Tk demo smoke với bảng
  ba cột và callback quản lý cũng pass.
- Foreground harness trên binary cuối đã thử trực tiếp và với `--wait-start`
  nhưng cửa sổ test bị mất foreground; kết quả bị loại, không ghi đè bằng
  chứng pass của binary trước. Computer Use sau restart không liệt kê native
  window nên không thể ép focus bằng công cụ đó.
- Host cuối đã bật lại bằng file cá nhân mặc định lúc **08:07:40** và báo
  `running enabled telex autocorrect hook-ready learning-on`.

### Bỏ giới hạn số hàng

- Theo yêu cầu tiếp theo, đã bỏ hard cap 256 hàng review ở cả C++ và Python.
  Cùng một source vẫn ghi đè hàng cũ; source mới luôn được nhận nếu file còn
  hợp lệ theo giới hạn dung lượng chung. Regression tạo/roundtrip **300 hàng** pass.
- Host binary không giới hạn hàng đã bật lại lúc **08:13:25**, trạng thái
  `running enabled telex autocorrect hook-ready learning-on`.

### Lưu cặp đã loại khỏi hàng chờ

- `Bỏ khỏi hàng chờ` nay chuyển đúng cặp `source → suggestion` sang danh sách
  **Đã loại khỏi hàng chờ** trong personal store. Cặp đó không được đưa vào
  hàng chờ/gợi ý lại sau reload hoặc restart; gợi ý khác cho cùng source không
  bị chặn. Nút **Gợi ý lại** xóa quyết định loại bỏ.
- Native manager và demo Tk đều hiển thị danh sách này. Approve/protect xóa
  các dismiss cũ của source. Xác minh cuối: **55 Python tests, 1.920 native
  checks, 8 TSF checks, 35 persistence checks và Tk smoke pass**.
- Host binary cuối đã bật lại lúc **08:16:54** và báo `running enabled telex
  autocorrect hook-ready learning-on`.

### Căn giữa cửa sổ Từ điển cá nhân

- Cửa sổ native không còn dùng vị trí `CW_USEDEFAULT`. Mỗi lần mở, nó chọn
  màn hình gần con trỏ, căn tâm ngang và đặt tâm dọc ở 50% vùng làm việc
  (giữa dải 30%–70%); vẫn giữ kích thước 790×690 để không cắt bộ điều khiển.
- Nếu vùng làm việc nhỏ hơn cửa sổ, kích thước được giới hạn theo vùng làm
  việc. Self-test thêm hai ca định vị; build Zig 0.13.0/O2/x64 pass và tổng
  **1.922 native checks pass**.
- Đo cửa sổ thật trên vùng làm việc `0,40–2560,1440`: rect
  `885,395–1675,1085`, tâm ngang `1280 = 1280`, vị trí tâm dọc `50%`.
  Host dùng file cá nhân mặc định vẫn chạy lúc **08:18:09**:
  `running enabled telex autocorrect hook-ready learning-on`.

### Trả focus sau khi xử lý lựa chọn cá nhân

- Sau **Cho phép học cặp này** hoặc **Không tự sửa từ này**, manager native
  chờ worker lưu xong, dựng lại bảng, chọn dòng nghi ngờ kế tiếp và nạp sẵn
  source/target của dòng đó. Nếu vừa xử lý dòng cuối, nó chọn dòng ngay trước;
  nếu hết hàng thì để bảng rỗng nhưng vẫn trả focus về bảng.
- Sau **Xóa lựa chọn đã học**, focus trở lại danh sách lựa chọn; giữ cùng chỉ
  số để chọn dòng kế tiếp, hoặc lùi một dòng khi vừa xóa dòng cuối.
- Thêm `scripts/test_personal_focus.py` dùng fixture riêng dưới `.cache` và
  chế độ host `--integration-test-personal-focus`; không đọc/ghi
  `state/personal.tsv`. Build Zig 0.13.0/O2/x64 pass; `Kiem tra.cmd` pass:
  19 vendor files, **55 Python tests, 1.925 native checks, 8 TSF checks,
  35 persistence checks và 6 focus integration checks**.
- Không đổi hook, SendInput, engine, dữ liệu correction hay input policy;
  vì vậy không chạy lại foreground typing harness. SHA256 exe mới được ghi
  trong `docs/build.json`.
- `scripts/package.py` nay loại cả thư mục chẩn đoán `.sentry-native` cùng
  cache/state/Git. ZIP được tạo lại và đối chiếu **98 tệp**: CRC và nội dung
  byte-for-byte với repo đều pass; không chứa fixture hoặc dữ liệu cá nhân.

## Khảo sát lịch sử clipboard kiểu ClipX — 09/10/2026

- Đã đọc lại `AGENTS.md`, `README.md`, toàn bộ `STATUS.md`, kiểm tra Git và mã
  host hiện có. Repo vẫn chưa có commit nền; toàn bộ source đang untracked nên
  phiên này chỉ phân tích và cập nhật tài liệu, không sửa binary/engine/hook.
- Kiểm tra tĩnh bộ cài người dùng cung cấp tại
  `D:\02. PC\01. Nhung thu can cai\clipx-1.0.3.9g-setup-x64.exe`: 215.358 byte,
  SHA256 `4D63764DB4FDC6A8AC3BE2EC39CA9F4F30CAB47AF43B706DA1AF641C9104BAC5`,
  NSIS 2/LZMA, không có chữ ký Authenticode hoặc metadata version. Không chạy
  hay cài bộ cài này trên máy làm việc.
- 7-Zip trích tĩnh vào `.cache/clipx-static`: `clipx.exe` là PE AMD64,
  423.424 byte, ngày build trong gói 28/07/2008, SHA256
  `637D77A8B79F738686F5099CA0A996481F369A2550BD4B56F5B4B844A50FA58E`,
  cũng không ký số. Gói còn `click.wav`, `whatsnew.txt`, uninstaller và DLL
  StartMenu của NSIS; không có source hoặc giấy phép để tái sử dụng mã.
- Chuỗi/import tĩnh cho thấy ClipX dùng clipboard viewer API cũ, đọc/ghi
  clipboard, history `.clx`, INI, popup/hotkey, text/bitmap/file list và plugin.
  Changelog xác nhận hotkey có thể cấu hình, menu paste/preview, lưu/nạp history
  và Vista clipboard API. Windows Defender platform 4.18.26080.4-0 quét riêng
  installer và `clipx.exe` đều báo không phát hiện đe dọa; kết quả này không
  thay thế chữ ký, provenance hoặc phân tích runtime.
- VietGPT hiện chỉ đăng ký `Ctrl+Shift+Space` và `Ctrl+Shift+F12`; chưa gọi API
  clipboard. Có thể thêm `Ctrl+Shift+V` bằng hotkey ID riêng và mô-đun clipboard
  native mà không phụ thuộc ClipX. Nên dùng `AddClipboardFormatListener` thay
  chuỗi viewer cũ, worker riêng cho đọc/ghi đĩa, popup lịch sử trên UI thread và
  giữ keyboard hook không I/O/chờ clipboard.
- Phạm vi MVP được đề xuất là text Unicode trước: opt-in mặc định tắt, tối đa
  số mục/dung lượng, loại trùng, nút xóa/pause, file local mã hóa bằng DPAPI
  theo tài khoản Windows và không lưu app/thời điểm. Khi chọn một mục, chỉ tự
  paste vào target vừa được policy xác nhận writable/non-password; target không
  rõ thì chỉ đặt lại clipboard hoặc từ chối. Bitmap/file-list, tìm kiếm, ghim
  và plugin là giai đoạn sau.
- `Ctrl+Shift+V` là phím phổ biến cho paste plain-text ở trình duyệt/terminal;
  hotkey toàn cục sẽ chiếm tổ hợp này nếu đăng ký thành công. Vì vậy cần cho đổi
  phím và nếu đăng ký lỗi thì chỉ tắt mô-đun clipboard, không làm host VietGPT
  thoát như hai hotkey lõi hiện tại.
- Máy hiện có mục cài ClipX tại `C:\Program Files\ClipX`; `clipx.exe` cài đặt
  khớp byte/hash với bản trích từ installer và không có process ClipX chạy.
  Không mở file history/cấu hình hoặc đọc clipboard hiện tại. Probe đăng ký rồi
  nhả ngay cho thấy global `Ctrl+Shift+V` đang khả dụng (`RegisterHotKey=true`).
- Rủi ro còn mở: Windows clipboard không cho biết chắc nội dung có phải mật
  khẩu/token; DPAPI chỉ bảo vệ dữ liệu trên đĩa, không ngăn tiến trình cùng user
  khi phiên đã mở. Cần người dùng chốt chính sách lưu (chỉ phiên hay qua restart),
  giới hạn/expiry và hành vi với ứng dụng mật khẩu trước khi triển khai.
- Không build, không chạy regression/harness, không thay trạng thái host/cài đặt
  và không tạo lại ZIP vì chưa có thay đổi sản phẩm; `.cache/clipx-static` chỉ là
  artefact chẩn đoán đã thuộc phạm vi loại khỏi gói. Lúc **22:11:04** có process
  VietGPT PID 3380 `Responding=True`; lệnh status quyền thường không nhận được
  output từ host hiện tại, phù hợp giới hạn UIPI đã ghi, nên không suy lại
  mode/hook/learning.
