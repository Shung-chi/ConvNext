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

Các script mặc định dùng GCC tại `C:\Strawberry\c\bin\g++.exe` và Vitis HLS 2021.2 tại `C:\Xilinx\Vitis_HLS\2021.2`. Có thể đổi đường dẫn qua tham số; xem tài liệu chi tiết trong thư mục dự án.

C simulation đủ kích thước đã PASS; C/RTL co-simulation cấu hình nhỏ đã PASS. Chưa kiểm chứng trên bo Zynq thật. Bản song song chưa đạt mục tiêu 40 MHz theo ước lượng HLS; xem báo cáo kết quả trước khi tích hợp phần cứng.
