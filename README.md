# ConvNeXt HLS

Mã C/C++ HLS cho một khối ConvNeXt với đầu vào 96 kênh, ảnh 32×32, cùng testbench, script Vitis HLS và tài liệu giải thích bằng tiếng Việt.

Toàn bộ dự án nằm trong thư mục [`convnext_hls`](convnext_hls/).

- [Tóm tắt đề, thuật toán và giải thích từng khối code](convnext_hls/README_VI.md)
- [Mã nguồn HLS](convnext_hls/convnext.cpp)
- [Testbench và mô hình chuẩn](convnext_hls/test_convnext.cpp)
- [Kết quả kiểm chứng và giới hạn hiện tại](convnext_hls/KET_QUA_KIEM_CHUNG.md)
- [Báo cáo do công cụ tạo](convnext_hls/reports/)

## Chạy trên Windows

```powershell
cd convnext_hls
.\run_cpu.ps1
.\run_hls.ps1 -Mode synth
```

Các script mặc định dùng `g++` trong PATH, Vitis HLS 2021.2 tại `C:\Xilinx\Vitis_HLS\2021.2` và thư mục build `C:\convnext_hls_build` (đổi bằng biến môi trường `CONVNEXT_BUILD_ROOT` hoặc tham số `-BuildRoot`). Xem tài liệu chi tiết trong thư mục dự án.

Lần tổng hợp ngày 30/11/2026 bằng Vitis HLS 2021.2: C simulation và C/RTL co-simulation cấu hình nhỏ đều PASS, bản optimized có chu kỳ ước lượng 18,25 ns với mục tiêu 25 ns. Lần đó công cụ bỏ qua năm pragma `DEPENDENCE`, nên các vòng DW, PW và LayerNorm chỉ đạt II=3. Code hiện tại đã viết lại các vòng tích lũy với chỉ số tĩnh, không cần pragma đó; bản này đã PASS toàn bộ test CPU nhưng **chưa được tổng hợp lại**, nên các báo cáo trong `reports/` vẫn là của lần chạy ngày 30/11. Chưa chạy co-simulation đầy đủ hoặc kiểm chứng trên bo Zynq thật. Xem [báo cáo kết quả](convnext_hls/KET_QUA_KIEM_CHUNG.md) và [phân tích log](convnext_hls/PHAN_TICH_HLS_20261130.md) trước khi tích hợp phần cứng.
