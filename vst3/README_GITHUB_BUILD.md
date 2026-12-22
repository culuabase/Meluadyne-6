# Hướng dẫn build MeLửa-dyne v1.2.6 (ARA2 VST3 cho Cubase) trên GitHub

Mỗi bản update sẽ **tự động đổi tên cả thư mục `.vst3` lẫn file `.zip` artifact theo version** (bản này là `MeLuadyne_v1.2.6_ARA2_VST3_Windows_x64.zip` và bên trong là `MeLuadyne_v1.2.6.vst3`), giúp không bị trùng tên hay ghi đè/xóa mất bản cũ.

## Có gì mới ở v1.2.6
- **Đảo lại chiều Zoom trái/phải (Web & VST3)**: kéo sang phải để phóng to (zoom IN), kéo sang trái để thu nhỏ (zoom OUT). Áp dụng cả công cụ kính lúp lẫn tay cầm góc dưới phải (Web).
- **Nhấn giữ nốt để nghe thử + nhãn rõ ràng `Tiếng khi nhấn nốt` (Web & VST3)**: nhấn giữ khoảng ~115–125ms mới phát tiếng, buông chuột tắt ngay lập tức.
- **Nút bật/tắt hiển thị nốt gốc màu xám (`Nốt gốc`) (Web & VST3)**, tự lưu trạng thái offline.
- **Đường vàng smooth chuyển nốt** chỉ kích hoạt khi rê chuột vào đoạn giữa 2 nốt (`30%–70%`), không còn ăn ở đầu/đuôi đường vàng tránh bấm nhầm.
- **Tự nhận diện Tone & Scale (Krumhansl-Schmuckler) + nút `Auto`** sau khi phân tích vocal, vẫn giữ đầy đủ chọn tay Key/Scale.
- **Logo `MeLửa-dyne studio` mới**: nổi bật chữ **`Lửa`** với biểu tượng ngọn lửa và chuyển sắc vàng–cam–đỏ.
- **Tự động lưu cài đặt công cụ & tùy chọn** qua lần mở sau (`localStorage` trên Web; `PropertiesFile` trên VST3).
- **Time Tool kéo dài/co ngắn biên nốt**: tự đẩy/rút ngắn duy nhất nốt kế bên (không xô lệch cả line).
- **Công cụ cắt (Split) giờ có thể gộp lại**: rê vào đường nối giữa 2 nốt liền kề sẽ hiện nhãn **`Gộp`**, bấm hoặc nháy đúp để nhập thành 1 nốt.
- **Đổi `PLUGIN_CODE` thành `ML27` & `BUNDLE_ID` riêng (`v126`)** để cài song song với các bản trước mà không bị đè.

## Cài đặt vào Cubase
1. Tải artifact **`MeLuadyne_v1.2.6_ARA2_VST3_Windows_x64.zip`** từ GitHub → tab **Actions**.
2. Giải nén sẽ được thư mục `MeLuadyne_v1.2.6_ARA2_VST3_Windows_x64/MeLuadyne_v1.2.6.vst3`.
3. Copy thư mục **`MeLuadyne_v1.2.6.vst3`** vào:
   - **Windows**: `C:\Program Files\Common Files\VST3\`
4. Mở Cubase → **Studio → VST Plug-in Manager → Rescan**.
5. Chọn 1 Audio Event vocal → **Audio → Extensions → MeLuadyne_v1.2.6**.
