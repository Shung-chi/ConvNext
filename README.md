# ConvNeXt HLS

Mã C/C++ HLS cho một khối ConvNeXt với đầu vào 96 kênh, ảnh 32×32, cùng testbench, script Vitis HLS và tài liệu giải thích bằng tiếng Việt.

Toàn bộ dự án nằm trong thư mục [`convnext_hls`](convnext_hls/).

- [Tóm tắt đề, thuật toán và giải thích từng khối code](convnext_hls/README_VI.md)
- [Mã nguồn HLS](convnext_hls/convnext.cpp)
- [Testbench và mô hình chuẩn](convnext_hls/test_convnext.cpp)
- [Kết quả chạy mới nhất — nguồn commit 37e3fa8](convnext_hls/KET_QUA_GUI_37e3fa8.md)
- [Kết quả lưu trữ của lần chạy trước — nguồn 45a8a3b](convnext_hls/KET_QUA_KIEM_CHUNG.md)
- [Báo cáo do công cụ tạo](convnext_hls/reports/)

## Chạy trên Windows

```powershell
cd convnext_hls
.\run_cpu.ps1
.\run_hls.ps1 -Mode synth
```

Các script mặc định dùng `g++` trong PATH, Vitis HLS 2021.2 tại `C:\Xilinx\Vitis_HLS\2021.2` và thư mục build `C:\convnext_hls_build` (đổi bằng biến môi trường `CONVNEXT_BUILD_ROOT` hoặc tham số `-BuildRoot`). Xem tài liệu chi tiết trong thư mục dự án.

Nguồn commit `37e3fa8` đã được chạy lại bằng Vitis HLS 2021.2 ngày 30/11/2026: baseline và optimized đều PASS C simulation đầy đủ và hoàn tất synthesis; C/RTL co-simulation smoke (C=8, H=5, W=6) PASS cả hai giao dịch bằng Verilog/XSim. Bản optimized có chu kỳ ước lượng 18,25 ns với mục tiêu 25 ns; latency tối đa 34.590.095 chu kỳ, giảm khoảng 16,8 lần so với baseline. Tài nguyên ước lượng là 257 BRAM18, 45 DSP, 31.034 FF và 33.016 LUT.

Các vòng tích lũy mới dùng chỉ số tĩnh và đã bỏ pragma `DEPENDENCE`. DW đạt II=7, PW đạt II=8 theo cách lặp chia nhóm; riêng `LN_VARIANCE` đạt II=16 so với mục tiêu 8 do giới hạn toán tử. So với bản optimized trước (`45a8a3b`, 93,2 triệu chu kỳ), latency giảm khoảng 2,7 lần.

Sau lần chạy này, `convnext.cpp` được sửa thêm hai điểm, **chưa tổng hợp lại**: `LN_VARIANCE` viết phép trừ thành phép cộng với `-mean` và dùng `fadd limit=2` (mục tiêu II=8 thay vì 16); `pw_read` và cột của depthwise được kẹp chỉ số để mọi lần đọc đều nằm trong mảng (nguồn khả nghi của HLS 214-167). Đầu ra trên CPU giống từng bit với `37e3fa8` ở cả baseline và optimized. Xem [kết quả và trạng thái co-simulation mới nhất](convnext_hls/KET_QUA_GUI_37e3fa8.md). Các báo cáo cũ ở `reports/` gốc và [phân tích pragma cũ](convnext_hls/PHAN_TICH_HLS_20261130.md) được giữ để đối chiếu; báo cáo mới nằm trong `reports/run_37e3fa8_gui/`. Chưa chạy co-simulation đầy đủ kích thước 96×32×32, implementation hoặc kiểm chứng trên bo Zynq thật.
