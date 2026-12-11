# Kiểm tra source và giấy phép

Kiểm tra ngày 06/10/2026; nguồn được tải vào workspace rồi kiểm tra trực tiếp.

## Các lựa chọn

| Nguồn | Nội dung kiểm tra | Quyết định |
|---|---|---|
| [UniKey chính thức](https://www.unikey.org/source.html) | Trang công bố source theo GPL; engine nằm trong x-unikey, GUI 3.62 là bản cũ | Xác nhận nguồn gốc và cách tiếp cận, không dùng GUI cổ làm nền |
| [Fcitx5-UniKey](https://github.com/fcitx/fcitx5-unikey) | Core C++ trong `unikey/`, frontend trong `src/`, editors Qt và test Fcitx | Vendor riêng core; không cần Fcitx/Qt |
| UniKey Windows hiện hành | Trang source không cung cấp một repo Windows mới nhất để build trực tiếp như dự án này | Không tuyên bố fork toàn bộ UniKey Windows hiện hành |

## Snapshot đã chọn

- Repository: `https://github.com/fcitx/fcitx5-unikey.git`
- Commit: `ed9170c35c1a6275d105e03d7f9bc4f674c1469c`
- Commit time: `2026-09-05T19:40:04-07:00`; subject: `bump version`.
- 19 tệp giữ nguyên byte, hash trong `third_party/SHA256SUMS.json`.
- `unikey/README` của upstream nói thư mục lấy từ x-unikey và có thay đổi phục
  vụ Fcitx. Đây là nguồn phái sinh được duy trì, không phải mirror nguyên bản
  đầy đủ của Windows UniKey.

Các tệp biên dịch: byteio, charset, convert, data, inputproc, mactab, pattern,
ukengine. Header đi kèm và README được giữ. Loại khỏi snapshot
`unikeyinputcontext.*`, `usrkeymap.*` và CMakeLists upstream vì host/custom
keymap của chúng phụ thuộc Fcitx. Telex/VNI không cần các tệp bị loại.

Adapter mới gọi `UkEngine` trực tiếp với `UkSharedMem` riêng cho từng phiên,
UTF-8 XUTF8 và tùy chọn được khởi tạo toàn bộ. Khóa toàn DLL bảo vệ trạng thái
charset dùng chung. Define `UNIKEYHOOK` cho các declaration export và undef
`WIN32` để tránh cấu trúc GUI cổ; `_WIN32` vẫn bật charset Windows.

## Giấy phép theo tệp

- GPL-2.0-or-later: byteio.*, charset.*, convert.cpp, data.*, keycons.h,
  pattern.*, vnconv.h.
- LGPL-2.0-or-later: inputproc.*, mactab.*, ukengine.*, vnlexi.h.
- Các fixture lấy từ `test/testunikey.cpp`: GPL-2.0-or-later, CSSlayer (2021).
- Phần Viet Keyboard by TD mới và dữ liệu soạn riêng: GPL-2.0-or-later.

Không suy luận “toàn bộ core là LGPL” từ header ukengine: converter/charset
được link vào DLL có GPL. Sản phẩm tổng hợp này chọn GPL-2.0-or-later. Bản đầy
đủ của hai giấy phép nằm trong LICENSES, GPL còn có ở LICENSE.

Khi phân phối DLL hoặc ứng dụng phái sinh: giữ thông báo tác giả/giấy phép,
cung cấp complete corresponding source cùng script build và các thay đổi,
bảo đảm người nhận có quyền theo GPL. Cách đơn giản cho bản thử là đưa cùng
repo source và binary. Không đổi nhãn hoặc bỏ thông báo LGPL trên các tệp
upstream. Xem văn bản giấy phép trong repo để áp dụng các điều khoản cụ thể.

## Cấu trúc upstream đã xem

`unikey/`: engine và charset; `src/`: frontend Fcitx; `data/`: cấu hình/icon;
`keymap-editor/`, `macro-editor/`: editor Qt; `test/`: integration tests Fcitx;
`LICENSES/`: GPL/LGPL. Root CMake yêu cầu Fcitx và không phù hợp cho host Windows
độc lập. Vì vậy repo mới có CMake/build script riêng và vendor core nguyên trạng.

Build thực tế thành công với Zig 0.13.0, x86_64-windows-gnu. Archive compiler
tải từ ziglang.org; SHA256 kiểm tra theo download index:
`d859994725ef9402381e557c60bb57497215682e355204d754ee3df75ee3c158`.
Compiler ở workspace trung gian, không được đưa vào repo hay cài toàn hệ thống.
