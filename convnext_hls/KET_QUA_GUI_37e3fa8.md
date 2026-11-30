# Kết quả chạy GUI — commit 37e3fa8

> **Báo cáo lưu trữ của nguồn `37e3fa8`:** bản sửa tiếp theo `9e15728` đã được chạy lại bằng Vitis HLS. `LN_VARIANCE` đạt II=8, không còn HLS 200-885; HLS 214-167 vẫn còn ở optimized và smoke. Đầu ra của cả 5 tensor kiểm thử giống từng bit với `37e3fa8` ở baseline và optimized. Xem [kết quả mới, số liệu và log cảnh báo](KET_QUA_HLS_9e15728.md). Các log của lần `37e3fa8` dưới đây được giữ nguyên.

- Commit nguồn: `37e3fa8b1f5ccd6b2efe70af93b4bc56300c1fd5` — Rewrite accumulation loops without DEPENDENCE pragmas.
- Ngày chạy: 30/11/2026, múi giờ Asia/Saigon.
- Repository trên máy: `D:\Shung\Vitis\ConvNext`.
- C simulation và C synthesis được chạy bằng các nút trong Vitis HLS 2021.2. Project baseline/smoke được tạo cấu hình trước bằng Tcl; project optimized được tạo bằng GUI.
- Smoke co-simulation được khởi chạy trong GUI, sau đó dừng vì log XML của GUI tăng mạnh và mô phỏng rất chậm. Lượt hoàn tất dùng cùng project, các cờ biên dịch và lệnh `cosim_design`, chạy batch và ghi đầu ra vào file. Log lượt GUI dừng được giữ riêng tại `reports/run_37e3fa8_gui/smoke/gui_attempt1_stopped`.
- Device `xc7z020-clg400-1`, Vivado IP flow, clock mục tiêu 25 ns, clock uncertainty 6,75 ns; `config_compile -pipeline_loops 0`.
- Baseline: `-std=c++11 -DCN_OPT=0`. Optimized: `-std=c++11 -DCN_OPT=1`. Smoke thêm `-DCN_C=8 -DCN_H=5 -DCN_W=6 -DCN_TB_QUICK`.
- Báo cáo và snapshot nguồn của lần chạy này: [reports/run_37e3fa8_gui](reports/run_37e3fa8_gui). Các báo cáo cũ tại thư mục reports gốc vẫn thuộc lần chạy trước.

## C simulation và synthesis

| Phiên bản | Csim | Clock ước lượng (ns) | Latency (chu kỳ, min–max) | BRAM18 | DSP | FF | LUT |
|---|---|---:|---:|---:|---:|---:|---:|
| baseline | PASS | 18.250 | 579,541,235–580,239,347 | 253 | 7 | 5,354 | 9,389 |
| optimized | PASS | 18.250 | 34,477,711–34,590,095 | 257 | 45 | 31,034 | 33,016 |
| smoke | PASS | 18.250 | 45,999–46,719 | 47 | 44 | 27,851 | 27,482 |

Optimized giảm latency ước lượng khoảng 16.77 lần so với baseline (so sánh worst case), và khoảng 2,7 lần so với bản optimized trước (`45a8a3b`: 93.249.935 chu kỳ, 33.582 so với 90.867 chu kỳ mỗi pixel). Clock ước lượng đạt mục tiêu 25 ns; đây là ước lượng HLS trước place-and-route.

Csim đầy đủ H=W=32, C=96: baseline và optimized đều vượt qua 5 ca kiểm thử đầu-cuối, cùng kiểm tra module LN/GELU. Sai số tuyệt đối lớn nhất đầu-cuối lần lượt là 1.415e-06 và 1.475e-06. Smoke H=5, W=6, C=8 vượt qua 2 ca đầu-cuối.

## C/RTL co-simulation smoke

- Verilog, Vivado XSim, H=5, W=6, C=8, hai giao dịch: **PASS**.
- Xem [báo cáo co-sim](reports/run_37e3fa8_gui/smoke/cosim/convnext_top_cosim.rpt). Đây là kiểm chứng cấu hình smoke; cấu hình đầy đủ đã chạy Csim và synthesis.

- XSim còn cảnh báo DSP48E1 OPMODE. Lượt hoàn tất giữ nguyên kiểm tra và cảnh báo mặc định; không vô hiệu hóa assertion của simulator. Kết luận PASS dựa trên đối chiếu đầu ra C/RTL, không dựa trên sự vắng mặt của cảnh báo.

## Pipeline và pragma

| Vòng optimized | II yêu cầu | II đạt | Số lần lặp |
|---|---:|---:|---:|
| DW_ROWS | 7 | 7 | 7 |
| GELU_LOOP | 1 | 1 | 384 |
| LN_MEAN | 8 | 8 | 12 |
| LN_VARIANCE | 8 | 16 | 12 |
| PW1_INPUT | 8 | 8 | 12 |
| PW2_INPUT | 8 | 8 | 48 |

- Nguồn mới đã bỏ các pragma DEPENDENCE. Log mới không có cảnh báo HLS 207-5551 về `dependent=true` như bản cũ.
- PW xử lý 8 phần tử đầu vào trong mỗi vòng, DW xử lý 7 tap trong mỗi vòng; II=8/7 tương ứng tốc độ trung bình một phần tử/tap mỗi chu kỳ trên mỗi lane khi pipeline ổn định. Không so sánh trực tiếp II theo nhóm với II của vòng một phần tử ở bản cũ.
- LN_VARIANCE chưa đạt II=8: báo cáo đạt II=16. Cảnh báo HLS 200-885 chỉ ra phép fadd không sắp lịch được vì giới hạn tài nguyên. Nguồn hiện giới hạn fsub/fmul/fadd mỗi loại một instance ở vòng này.
- Log synthesis còn cảnh báo HLS 214-167 “The program may have out of bound array access” và cảnh báo không flatten được một số vòng. Csim và smoke co-sim PASS trong các kích thước đã chạy; kết quả đó chưa chứng minh mọi kích thước tham số hóa đều hợp lệ.
- GELU LUT 4096 × 32 bit dùng 8 BRAM18. Mỗi ma trận PW dùng 4 bank lo × 16 BRAM18 + 4 bank hi × 2 BRAM18 = 72 BRAM18.
- Không sửa mã tính toán trong quá trình chạy. Chưa có DATAFLOW giữa các tầng trong commit này; chưa chạy implementation hoặc thử trên board.

## Truy vết

- [summary.json](reports/run_37e3fa8_gui/summary.json) chứa số liệu đọc từ XML, cảnh báo GUI và SHA-256 của 4 file nguồn (chuẩn hóa CRLF thành LF).
- Mỗi thư mục baseline/optimized/smoke chứa báo cáo synthesis, log Csim, cấu hình và log cảnh báo riêng. Không dùng vitis_hls.log dùng chung của nhiều cửa sổ để quy kết kết quả.
- Các project gốc: `D:\Shung\Vitis\cn37_baseline`, `D:\Shung\Vitis\cn37_optimized`, `D:\Shung\Vitis\cn37_smoke`.
