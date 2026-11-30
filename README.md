# ConvNeXt HLS

Mã C/C++ HLS cho một khối ConvNeXt với đầu vào 96 kênh, ảnh 32×32, cùng testbench, script Vitis HLS và tài liệu giải thích bằng tiếng Việt.

Toàn bộ dự án nằm trong thư mục [`convnext_hls`](convnext_hls/).

- [Tóm tắt đề, thuật toán và giải thích từng khối code](convnext_hls/README_VI.md)
- [Mã nguồn HLS](convnext_hls/convnext.cpp)
- [Testbench và mô hình chuẩn](convnext_hls/test_convnext.cpp)
- [Kết quả chạy mới nhất — nguồn commit 9e15728](convnext_hls/KET_QUA_HLS_9e15728.md)
- [Kết quả lần chạy nguồn 37e3fa8](convnext_hls/KET_QUA_GUI_37e3fa8.md)
- [Kết quả lưu trữ của lần chạy trước — nguồn 45a8a3b](convnext_hls/KET_QUA_KIEM_CHUNG.md)
- [Báo cáo do công cụ tạo](convnext_hls/reports/)

## Chạy trên Windows

```powershell
cd convnext_hls
.\run_cpu.ps1
.\run_hls.ps1 -Mode synth
```

Các script mặc định dùng `g++` trong PATH, Vitis HLS 2021.2 tại `C:\Xilinx\Vitis_HLS\2021.2` và thư mục build `C:\convnext_hls_build` (đổi bằng biến môi trường `CONVNEXT_BUILD_ROOT` hoặc tham số `-BuildRoot`). Xem tài liệu chi tiết trong thư mục dự án.

Nguồn commit `9e15728` đã được chạy lại bằng Vitis HLS 2021.2 ngày 30/11/2026: baseline và optimized đều PASS C simulation đầy đủ và hoàn tất synthesis; Verilog/XSim co-simulation smoke (C=8, H=5, W=6) PASS cả hai giao dịch. Bản optimized có chu kỳ ước lượng 18,25 ns với mục tiêu 25 ns; latency tối đa 34.499.983 chu kỳ, giảm khoảng 16,8 lần so với baseline. Tài nguyên ước lượng là 257 BRAM18, 45 DSP, 31.046 FF và 33.604 LUT.

`LN_VARIANCE` đã đạt II=8 và không còn cảnh báo HLS 200-885. Các vòng DW=7, PW=8, LN_MEAN=8 và GELU=1 giữ đúng II yêu cầu. So với `37e3fa8`, latency giảm 90.112 chu kỳ (88 chu kỳ/pixel, khoảng 0,26%); so với optimized của `45a8a3b` (93,2 triệu chu kỳ), nhanh hơn khoảng 2,7 lần.

Cảnh báo HLS **214-167 vẫn còn** trong optimized và smoke dù đã kẹp chỉ số. Log không chỉ rõ dòng gây ra cảnh báo; chưa xác định được nguồn còn lại. Cả 5 cấu hình CPU PASS; cả 5 tensor đầu ra giống từng bit với `37e3fa8` ở baseline và optimized; phép thử đảo lo/hi trong bản sao `pw_read` FAIL như mong đợi. Xem [báo cáo và trạng thái co-simulation](convnext_hls/KET_QUA_HLS_9e15728.md), kèm log mới tại `reports/run_9e15728/`. Các báo cáo cũ trong `reports/` gốc và `reports/run_37e3fa8_gui/` được giữ để đối chiếu. Chưa chạy co-simulation đầy đủ kích thước 96×32×32, implementation hoặc kiểm chứng trên bo Zynq thật.
