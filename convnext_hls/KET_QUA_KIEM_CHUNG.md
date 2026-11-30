# Kết quả kiểm chứng ngày 30 tháng 11 năm 2026

> **Báo cáo lưu trữ của nguồn commit `45a8a3b`:** số liệu dưới đây và các file trực tiếp trong `reports/` thuộc lần chạy trước khi viết lại vòng tích lũy. Xem [kết quả mới nhất của 9e15728](KET_QUA_HLS_9e15728.md), dữ liệu tại `reports/run_9e15728/`, và [lần chạy trung gian 37e3fa8](KET_QUA_GUI_37e3fa8.md). `reports/source_sha256.txt` ghi hash của nguồn cũ; hash nguồn 9e15728 nằm trong `reports/run_9e15728/summary.json`.

Tệp này do `collect_reports.py` sinh từ báo cáo và log của công cụ. Mã nguồn được kiểm tra bằng Vitis HLS 2021.2. Hai bản đều dùng C=96, H=W=32, float, GELU LUT và chip xc7z020-clg400-1. Clock yêu cầu được ghi riêng trong bảng. Các số dưới đây lấy từ báo cáo tổng hợp, chưa phải số đo trên bo.

## C simulation

Cả baseline và optimized đạt toàn bộ kiểm thử trên C simulator của Vitis HLS. Không có phần tử sai theo ngưỡng testbench.

- baseline: max_abs lớn nhất của đầu ra toàn khối 1,415e-6 trên 5 test end-to-end.
- optimized: max_abs lớn nhất của đầu ra toàn khối 1,535e-6 trên 5 test end-to-end.
- GELU LUT: max_abs 1,753e-6 so với erf tại 40.001 điểm lấy mẫu trên [−10,10].

## HLS synthesis

| Bản | Chu kỳ yêu cầu ns | Chu kỳ ước lượng ns | Latency max chu kỳ | BRAM 18K | DSP | FF | LUT |
|---|---:|---:|---:|---:|---:|---:|---:|
| baseline | 25.00 | 18.250 | 627,031,027 | 253 | 7 | 5299 | 9307 |
| optimized | 25.00 | 18.250 | 93,249,935 | 254 | 15 | 25394 | 36353 |

- baseline: chu kỳ ước lượng 18.250 ns nằm trong mục tiêu 25.00 ns ở mức HLS; vẫn cần kiểm tra implementation.
- optimized: chu kỳ ước lượng 18.250 ns nằm trong mục tiêu 25.00 ns ở mức HLS; vẫn cần kiểm tra implementation.

Chip có 280 BRAM 18K, 220 DSP, 106400 FF và 53200 LUT theo báo cáo công cụ. Tổng hợp thành RTL không đồng nghĩa đã place-and-route thành công. Clock ước lượng cũng chưa xác nhận timing thực tế. Các vòng có yêu cầu II=1 có thể đạt II lớn hơn; xem dòng `Pipelining result` trong `reports/*_hls.log`.

Bản chụp báo cáo của lần chạy cũ nằm trực tiếp trong `reports/`. File `reports/source_sha256.txt` ghi hash của bộ nguồn được tổng hợp trong lần đó.

## Những bước cần ghi nhận riêng

Chưa chạy co-simulation đầy đủ kích thước 96×32×32. Chưa xác nhận Vivado implementation của toàn hệ thống, bitstream hay demo trên bo Zynq. `zynq_driver.h` là mã chuẩn bị tích hợp, chưa được xác minh trên BSP và bo thật.

## C/RTL co-simulation cấu hình nhỏ đã PASS

Chạy XSim với cùng mã tính toán, C=8, H=5, W=6 và CN_TB_QUICK; clock mô phỏng yêu cầu 25 ns. C post-check đạt: random frame 1 max_abs 3,248e-7, zero scale => identity max_abs 0,000e0. Xem `reports/smoke_cosim.rpt` và `reports/smoke_postcheck.txt`.

Đây là kiểm chứng cấu hình nhỏ; không chứng minh co-simulation của RTL 96×32×32 và không xác nhận timing vật lý.
