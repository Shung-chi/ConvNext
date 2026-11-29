# Kết quả kiểm chứng

> **Trạng thái ngày 29 tháng 11 năm 2026:** mã nguồn đã được sửa để khắc phục các vi phạm II và timing tìm thấy trong báo cáo HLS (xem mục "Thay đổi chưa tổng hợp lại"). Bản sửa **mới chỉ được kiểm chứng trên CPU bằng GCC**. Các file trong `reports/` và bảng HLS dưới đây vẫn là kết quả của **phiên bản trước**; `reports/source_sha256.txt` vì thế không còn khớp với source hiện tại. Sau khi chạy lại Vitis HLS, chạy `python collect_reports.py` để sinh lại toàn bộ tệp này từ báo cáo mới.

## Kiểm chứng CPU của phiên bản hiện tại

`run_cpu.ps1` với MinGW GCC, ngưỡng testbench mới `2e-5 + 2e-5·|expected|`. Tất cả cấu hình PASS, không có phần tử sai:

| Cấu hình | Kích thước | max_abs lớn nhất toàn khối |
|---|---|---:|
| baseline (`CN_OPT=0`) | 96×32×32, 5 test | 1,355e-6 |
| optimized (`CN_OPT=1`) | 96×32×32, 5 test | 1,355e-6 |
| smoke baseline | C=8, H=5, W=6 | 3,307e-7 |
| smoke optimized | C=8, H=5, W=6 | 3,307e-7 |
| optimized, `CN_GELU_LUT=0` | 96×32×32, quick | 1,129e-7 |

- GELU LUT 4096 điểm: max_abs 1,521e-6 so với erf tại 40.001 điểm trên [−10,10].
- LayerNorm: thêm test giải tích với đầu vào ±a xen kẽ, ngoài test phương sai bằng 0.
- Thử đột biến: cố ý đọc sai một ô của phần trọng số "hi" thì test random frame FAIL với 97.967 phần tử sai, nên cách đánh địa chỉ bank mới thực sự được kiểm tra.

## Thay đổi chưa tổng hợp lại

| Vấn đề trong báo cáo cũ | Sửa trong code | Kỳ vọng, cần Vitis HLS xác nhận |
|---|---|---|
| `GELU_LOOP` II=14, đường găng `fmul` 40,9 ns | `gelu_vector(in, out)` dùng hai mảng riêng thay vì ghi đè tại chỗ | II=1, chu kỳ ước lượng về dưới 25 ns |
| `DW_TAPS`, `PW1_INPUT`, `PW2_INPUT` II=3 | `#pragma HLS DEPENDENCE ... distance=8 dependent=true` cho `partial` | II=1; latency mỗi pixel giảm khoảng 3 lần |
| Bảng GELU 4097 phần tử chiếm 16 BRAM18 | Bảng đúng 4096 phần tử | 8 BRAM18 |
| Chia/mod cho 9 và mux 9:1 trên mỗi lane PW (LUT 85%) | Mỗi lane có bank riêng, chia thành phần lo 2^k và phần hi nhỏ | Giảm LUT, số BRAM trọng số giữ 72/lớp |
| `LN_MEAN`, `LN_VARIANCE` không pipeline | Pipeline với 8 tổng con | Giảm khoảng 1.000 chu kỳ/pixel |
| `LOAD_DW` II=6 do đọc xen kẽ 5 vùng `params` | Mỗi vector tham số đọc bằng một vòng liên tục | II=1 khi nạp trọng số |

Không thêm `DATAFLOW` giữa các tầng: cần thiết kế lại bằng stream/FIFO và chỉ kiểm chứng được bằng Vitis HLS và co-simulation.

## Kết quả HLS của phiên bản trước (27/11/2026)

C simulation của Vitis HLS: baseline max_abs 1,415e-6; optimized 1,535e-6; GELU LUT 4097 điểm 1,753e-6.

| Bản | Chu kỳ yêu cầu ns | Chu kỳ ước lượng ns | Latency max chu kỳ | BRAM 18K | DSP | FF | LUT |
|---|---:|---:|---:|---:|---:|---:|---:|
| baseline | 25.00 | 18.250 | 3,271,943,836 | 260 | 19 | 7480 | 11218 |
| optimized | 25.00 | 40.928 | 103,665,151 | 261 | 41 | 48127 | 45584 |

Chip xc7z020-clg400-1 có 280 BRAM 18K, 220 DSP, 106.400 FF và 53.200 LUT. Bản optimized cũ chưa đạt clock 25 ns. Co-simulation cấu hình nhỏ (C=8, H=5, W=6, clock 10 ns) đã PASS với max_abs 3,248e-7; xem `reports/smoke_cosim.rpt`.

## Những bước chưa thực hiện

Chưa tổng hợp lại bản sửa. Chưa chạy co-simulation đầy đủ kích thước 96×32×32. Chưa xác nhận Vivado implementation của toàn hệ thống, bitstream hay demo trên bo Zynq. `zynq_driver.h` là mã chuẩn bị tích hợp, chưa được xác minh trên BSP và bo thật.
