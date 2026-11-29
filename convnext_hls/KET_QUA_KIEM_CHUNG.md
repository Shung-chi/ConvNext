# Kết quả kiểm chứng ngày 27 tháng 11 năm 2026

Mã nguồn được kiểm tra trên Windows bằng GCC và Vitis HLS 2021.2. Hai bản đều dùng C=96, H=W=32, float, GELU LUT và chip xc7z020clg400-1. Clock yêu cầu được ghi riêng trong bảng. Các số dưới đây lấy từ báo cáo tổng hợp, chưa phải số đo trên bo.

## C simulation

Cả baseline và optimized đạt toàn bộ kiểm thử trên GCC và C simulator của Vitis HLS: LN/GELU, random frame 1, zero input với bias, corner impulses, random frame 2 thay trọng số và zero Layer Scale. Không có phần tử sai theo ngưỡng testbench.

- Baseline: max_abs lớn nhất của đầu ra toàn khối 1,415e-6.
- Optimized: max_abs lớn nhất của đầu ra toàn khối 1,535e-6.
- GELU LUT: max_abs 1,753e-6 so với erf tại 40.001 điểm lấy mẫu trên [−10,10].
- Zero Layer Scale: đầu ra bằng đầu vào với sai số 0 trong các test này.

## HLS synthesis

| Bản | Chu kỳ yêu cầu ns | Chu kỳ ước lượng ns | Latency max chu kỳ | BRAM 18K | DSP | FF | LUT |
|---|---:|---:|---:|---:|---:|---:|---:|
| baseline | 25.00 | 18.250 | 3,271,943,836 | 260 | 19 | 7480 | 11218 |
| optimized | 25.00 | 40.928 | 103,665,151 | 261 | 41 | 48127 | 45584 |

- baseline: chu kỳ ước lượng 18.250 ns nằm trong mục tiêu 25.00 ns ở mức HLS; vẫn cần kiểm tra implementation.
- optimized: chu kỳ ước lượng 40.928 ns lớn hơn mục tiêu 25.00 ns; chưa đạt clock yêu cầu. Fmax ước lượng khoảng 24.43 MHz, chưa được xác nhận bằng implementation.

Chip có 280 BRAM 18K, 220 DSP, 106.400 FF và 53.200 LUT theo báo cáo công cụ. So sánh từng tài nguyên với giới hạn; tổng hợp thành RTL không đồng nghĩa đã place-and-route thành công. Clock ước lượng cũng chưa xác nhận timing thực tế. Các vòng có yêu cầu II=1 có thể đạt II lớn hơn; xem log và báo cáo từng mô-đun.

VHDL và Verilog đã được công cụ sinh tại thư mục build. Bản chụp báo cáo nằm trong `reports/`. File `reports/source_sha256.txt` xác nhận các source được tổng hợp trùng với bộ mã giao kèm.

## Những bước cần ghi nhận riêng

C/RTL co-simulation được ghi ở phần bổ sung bên dưới nếu đã hoàn tất. Chưa chạy co-simulation đầy đủ kích thước 96×32×32. Chưa xác nhận Vivado implementation của toàn hệ thống, bitstream hay demo trên bo Zynq. `zynq_driver.h` là mã chuẩn bị tích hợp, chưa được xác minh trên BSP và bo thật.


## C/RTL co-simulation cấu hình nhỏ đã PASS

Chạy XSim với cùng mã tính toán, C=8, H=5, W=6 và CN_TB_QUICK; clock mô phỏng yêu cầu 10 ns. Hai giao dịch top-level hoàn tất: random frame và zero Layer Scale. C post-check đạt, max_abs của frame ngẫu nhiên 3,248e-7, identity sai số 0. Xem `reports/smoke_cosim.rpt` và `reports/smoke_postcheck.txt`.

Đây là kiểm chứng cấu hình nhỏ với ràng buộc clock khác lần tổng hợp 96 kênh; không chứng minh co-simulation của RTL 96×32×32, không xác nhận timing vật lý. XSim phát nhiều cảnh báo DSP48E1 OPMODE khi mô phỏng; không có lỗi đối chiếu đầu ra và công cụ kết luận PASS. Chưa xác minh nguyên nhân đầy đủ của các cảnh báo này.
