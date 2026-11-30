# Kết quả Vitis HLS — nguồn commit 9e15728

- Nguồn: `9e157287ff60bb74a6a2d732104f58bde48ef348`; ngày chạy 30/11/2026 (Asia/Saigon).
- Chạy bằng script trong repository, Vitis HLS 2021.2, Vivado IP flow, `xc7z020clg400-1`, clock mục tiêu 25 ns và `config_compile -pipeline_loops 0` như lần `37e3fa8`.
- Nguồn đã staging và kiểm tra SHA-256; các marker hoàn tất do `run_hls.tcl` tạo sau khi lệnh kiểm chứng chạy thành công. Mỗi cấu hình có project và log riêng.
- Báo cáo nguyên bản và nguồn snapshot: [reports/run_9e15728](reports/run_9e15728). Báo cáo của các lần trước được giữ nguyên trong thư mục riêng.

## Đối chiếu các yêu cầu

| Kiểm tra | Kết quả |
|---|---|
| LN_VARIANCE đạt II=8 | ĐẠT; II=8 |
| Không còn HLS 200-885 ở optimized | ĐẠT |
| Không còn HLS 214-167 ở optimized | CHƯA ĐẠT; 1 cảnh báo |
| DW=7, PW=8, LN_MEAN=8, GELU=1 | ĐẠT |
| 5 cấu hình CPU | PASS |
| So sánh từng bit với 37e3fa8 | PASS, 5 tensor đầy đủ mỗi bản baseline/optimized |
| Đảo lo/hi trong pw_read trên bản sao | FAIL như mong đợi; tối đa 98,304 phần tử sai |
| Csim baseline/optimized và Csim smoke | PASS |
| Verilog/XSim co-simulation smoke C=8, H=5, W=6 | PASS, hai giao dịch |

## Synthesis

| Bản | Clock ước lượng (ns) | Latency min–max (chu kỳ) | BRAM18 | DSP | FF | LUT |
|---|---:|---:|---:|---:|---:|---:|
| baseline | 18.250 | 579,541,235–580,239,347 | 253 | 7 | 5,370 | 9,529 |
| optimized | 18.250 | 34,387,599–34,499,983 | 257 | 45 | 31,046 | 33,604 |
| smoke | 18.250 | 45,789–46,509 | 47 | 44 | 27,739 | 27,621 |

So với optimized của `37e3fa8` (34,590,095 chu kỳ), latency tối đa giảm 90,112 chu kỳ, tương đương 88.00 chu kỳ/pixel và 0.261%. So với baseline hiện tại, optimized nhanh hơn khoảng 16.82 lần theo latency ước lượng.

BRAM18 và DSP giữ nguyên; tổng tài nguyên tăng 12 FF và 588 LUT. Module pipeline LN_VARIANCE giảm từ 197 xuống 109 chu kỳ cho mỗi pixel.

Đây là số ước lượng HLS trước implementation; chưa có timing sau place-and-route hoặc phép đo trên board.

| Vòng optimized | II yêu cầu | II đạt |
|---|---:|---:|
| DW_ROWS | 7 | 7 |
| LN_MEAN | 8 | 8 |
| LN_VARIANCE | 8 | 8 |
| PW1_INPUT | 8 | 8 |
| PW2_INPUT | 8 | 8 |
| GELU_LOOP | 1 | 1 |

## Cảnh báo cần tiếp tục xử lý

HLS 214-167 vẫn xuất hiện ở optimized (1 lần) và smoke (1 lần). Log này không chỉ rõ vị trí truy cập, nên chưa đủ căn cứ xác định cảnh báo còn lại đến từ `pw_read`, depthwise hay phần khác. Không kết luận việc kẹp chỉ số đã loại hết cảnh báo.

- [Log optimized đầy đủ](reports/run_9e15728/raw/optimized_hls.log).
- [Trích log quanh cảnh báo](reports/run_9e15728/optimized/warning_excerpts.txt).
- [Log smoke đầy đủ](reports/run_9e15728/smoke/hls.log).
- XSim còn cảnh báo DSP48E1 OPMODE; giữ nguyên assertion và thiết lập mặc định, đối chiếu C/RTL vẫn PASS.

## CPU và truy vết

- [Log 5 cấu hình](reports/run_9e15728/cpu/regression.log). Compiler và cờ biên dịch được lưu cùng báo cáo.
- So sánh từng bit dùng cùng GCC/O2 và cùng dữ liệu của testbench. Bản sao testbench chỉ thêm thao tác ghi tensor tại đầu hàm `compare`; mỗi variant ghi 5 tensor, tổng 1.966.080 byte. So sánh trực tiếp toàn bộ byte và ghi SHA-256; không so sánh baseline với optimized.
- [Hash đầu ra và kết quả mutation](reports/run_9e15728/cpu/bitwise_mutation_summary.json), [log mutation](reports/run_9e15728/cpu/mutation.log). Mutation chỉ nằm trong bản sao thử nghiệm; không đưa vào mã nguồn tính toán.
- [summary.json](reports/run_9e15728/summary.json) ghi commit nguồn, hash file, số liệu XML, II và số cảnh báo đọc từ log.
- Chưa thêm DATAFLOW giữa các tầng, chưa đổi CN_LANES, chưa chạy co-simulation đầy đủ kích thước 96×32×32 hoặc thử trên board.
