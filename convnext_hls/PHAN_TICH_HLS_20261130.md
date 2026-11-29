# Phân tích lần chạy Vitis HLS ngày 30 tháng 11 năm 2026

Chạy với Vitis HLS 2021.2, part `xc7z020clg400-1` và ràng buộc clock 25 ns. Báo cáo đầy đủ và mã nguồn được kiểm tra SHA-256 nằm trong thư mục `reports/`; số liệu tổng hợp và kiểm thử nằm trong `KET_QUA_KIEM_CHUNG.md`.

## Pragma và II

Vitis đưa cả năm pragma `DEPENDENCE` vào mục **Ignored Pragmas** và báo:

```text
WARNING: [HLS 207-5551] unexpected pragma argument 'true', expects identifier
```

Các vị trí là `convnext.cpp` dòng 49, 87, 104, 145 và 228. Trích từ `reports/optimized_hls.log`:

```text
Target II = 1, Final II = 3, loop 'DW_TAPS'
Target II = 1, Final II = 3, loop 'LN_MEAN'
Target II = 1, Final II = 3, loop 'LN_VARIANCE'
Target II = 1, Final II = 3, loop 'PW1_INPUT'
Target II = 1, Final II = 1, loop 'GELU_LOOP'
Target II = 1, Final II = 3, loop 'PW2_INPUT'
```

Không được coi các pragma bị bỏ qua là đã có tác dụng. Cần sửa và xác minh cú pháp, sau đó tổng hợp và kiểm chứng lại trước khi kết luận II=1.

## Clock và bộ nhớ

Clock bản optimized được HLS ước lượng 18,250 ns; mục tiêu là 25 ns. Tổng tài nguyên ước lượng gồm 254 BRAM18, 15 DSP, 25.394 FF và 36.353 LUT. Đây chưa phải timing hay tài nguyên sau implementation.

Bảng GELU 4096×32 dùng 8 BRAM18 theo `reports/optimized_gelu_vector_csynth.rpt`. Mỗi ma trận pointwise dùng 72 BRAM18: 4 bank phần `lo` × 16 và 4 bank phần `hi` × 2. Hai ma trận dùng tổng cộng 144 BRAM18; số này đã nằm trong tổng 254 BRAM18.

## Phạm vi kiểm chứng

Hai bản full-size đã PASS C simulation; RTL Verilog cấu hình nhỏ C=8, H=5, W=6 đã PASS C/RTL co-simulation. XSim phát các cảnh báo DSP48E1 OPMODE trong mô phỏng; chưa xác định đầy đủ nguyên nhân. Chưa chạy co-simulation full-size, implementation toàn hệ thống hoặc demo trên bo. Chưa thêm DATAFLOW giữa các tầng.
