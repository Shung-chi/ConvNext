# Code và giải thích bài cuối kỳ ConvNeXt HLS

Đây là bộ mã tham khảo có thể chạy để học và phát triển bài trong `D:/Download/Y2627I_Final_Project.docx`. Mục tiêu là thực hiện suy luận của **một khối ConvNeXt**, đầu vào 96 kênh, cao 32, rộng 32. Bộ mã có mô hình phần cứng, mô hình chuẩn độc lập, kiểm thử và script HLS. Dữ liệu kiểm thử được sinh giả lập; chưa có bộ trọng số đã huấn luyện để đánh giá độ chính xác phân loại.

## 1. Tóm tắt đề và sản phẩm cần có

| Việc đề yêu cầu | Tệp hoặc cách thực hiện |
|---|---|
| Nêu thuật toán từng mô-đun | Công thức và phần giải thích bên dưới |
| Viết mô hình mức cao và hàm top | `convnext.h`, `convnext.cpp` |
| Viết testbench, chạy C simulation | `test_convnext.cpp`; chế độ `csim` |
| Tổng hợp thành RTL VHDL/Verilog | Chế độ `synth`; HLS tạo RTL |
| C/RTL co-simulation | Chế độ `cosim`; `smoke` dùng kích thước nhỏ để kiểm tra nhanh |
| Tối ưu code và dẫn hướng HLS | So sánh `baseline` với `optimized` |
| Triển khai trên Zynq-7000, đo tài nguyên và hiệu năng | Xuất IP, nối hệ thống Vivado, tạo bitstream, chạy Vitis; xem mục 8 |

Đề còn yêu cầu báo cáo theo mẫu: thông tin và đóng góp của hai thành viên, địa chỉ repo/Drive, abstract 5–10 dòng, keywords, giới thiệu, thuật toán, mô hình C/testbench, tối ưu, đánh giá, kết quả Zynq, kết luận và tài liệu tham khảo. Nộp báo cáo trước buổi trình bày, muộn nhất một ngày trước ngày thi; mang laptop và sản phẩm để demo. Cần ghi đúng đóng góp và kết quả tự thực hiện, tuân thủ yêu cầu về tính nguyên gốc của bài.

## 2. Kiến trúc và kích thước dữ liệu

```text
X [32,32,96] ───────────────────────────────────────────────┐
   │                                                       │
   DWConv 7×7, stride 1, padding 3, groups 96                │
   │ [32,32,96]                                            │
   LayerNorm theo 96 kênh ở TỪNG vị trí (h,w)               │
   │ [32,32,96]                                            │
   Pointwise 1×1, 96 → 384                                  │
   │ [32,32,384]                                           │
   GELU                                                    │
   │ [32,32,384]                                           │
   Pointwise 1×1, 384 → 96                                  │
   │ [32,32,96]                                            │
   Layer Scale theo kênh                                   │
   │                                                       │
   + ◄─────────────────────────────────────────────────────┘
   │
Y [32,32,96]
```

**Layer Scale có trong Hình 1 của file Word**, dù phần chú thích chữ không liệt kê riêng. Vì vậy code có cả Layer Scale. Hệ số LayerNorm `gamma` và hệ số Layer Scale `scale` là hai bộ tham số khác nhau.

Thiết kế dùng batch bằng 1, kiểu `float` 32 bit, bố trí **NHWC** (trục kênh liên tiếp trong bộ nhớ). Đề ghi `C,H,W = 96,32,32` để mô tả kích thước; lựa chọn bố trí bộ nhớ ở đây không làm thay đổi phép tính. Địa chỉ phần tử là `(h * 32 + w) * 96 + c`. Nếu dữ liệu phần mềm ở dạng CHW/NCHW, phải đổi thứ tự trước khi truyền cho IP.

Chỉ thực hiện inference. Không dùng DropPath ngẫu nhiên. Nếu muốn bỏ Layer Scale, đặt tất cả `scale[c] = 1`; đặt `scale[c] = 0` thì toàn khối phải trả lại X.

## 3. Thuật toán và giải thích từng khối code

### `convnext.h` — kích thước và giao diện

`CN_C=96`, `CN_H=CN_W=32`, `CN_E=4*CN_C=384`. `CN_SIZE=98304` là số phần tử một tensor vào/ra. File cũng định nghĩa vị trí các bộ trọng số trong mảng `params`. Mọi kích thước cố định tại thời điểm tổng hợp, giúp HLS suy ra kích thước bộ nhớ và số vòng lặp. Đổi kích thước cần tổng hợp lại IP.

Hàm top nhận ba vùng DDR riêng biệt:

```cpp
void convnext_top(const float input[CN_SIZE],
                  const float params[CN_PARAMS], float output[CN_SIZE]);
```

`input`, `params`, `output` không được chồng địa chỉ. File dùng đuôi `.cpp` vì Vitis HLS hỗ trợ C/C++ và thư viện `hls_math.h` có namespace C++; các mô-đun vẫn viết bằng vòng lặp và mảng tĩnh. Đây không phải mô hình dùng PyTorch để thay cho thiết kế HLS.

### `depthwise_pixel` — tích chập riêng từng kênh

Tại vị trí `(h,w,c)`:

```text
D[h,w,c] = b_dw[c] + Σ_ky Σ_kx W_dw[c,ky,kx] * X[h+ky-3,w+kx-3,c]
```

Chỉ cộng các điểm nằm trong ảnh; phần ngoài ảnh tương đương bằng 0. Mỗi kênh có 49 trọng số và không trộn với kênh khác. Giống Conv2d trong các framework học sâu, phép tính này là cross-correlation, không đảo kernel.

Vòng `ky` duyệt 7 hàng kernel; vòng `kx` bên trong được unroll. `cb` chọn nhóm kênh, `l` chọn kênh trong nhóm. Ở bản tối ưu, mỗi cột kernel `kx` có tổng con riêng `partial[kx][l]`, nên mỗi tổng con chỉ được cộng một lần trong mỗi lượt `ky` (II=7). `ring` là vị trí của hàng ảnh `y+ky-3` trong bộ đệm vòng, tăng dần thay vì tính `%7` cho mọi tap. Cuối cùng cộng các tổng con theo cây rồi cộng bias để tạo đầu ra.

### `layernorm_pixel` — chuẩn hóa theo kênh

```text
mu  = Σ_c D[c] / 96
var = Σ_c (D[c] - mu)^2 / 96
N[c] = gamma[c] * (D[c] - mu) / sqrt(var + 1e-6) + beta[c]
```

Hàm nhận vector 96 kênh của **một pixel**, không lấy mean/variance chung trên toàn ảnh. Dùng phương sai chia cho C, không chia C−1. `epsilon` tránh chia cho 0 khi các kênh giống nhau. Code tính mean trước, sau đó phương sai từ độ lệch, giúp hạn chế mất chính xác do trừ hai số lớn gần nhau. Ở bản tối ưu, hai tổng này dùng 8 tổng con (`mean_part`, `var_part`): mỗi lượt vòng lặp xử lý 8 kênh với II mục tiêu 8, kênh `c0+s` cộng vào tổng con `s`, rồi 8 tổng con được cộng theo cây. Nguồn `37e3fa8` đạt II=16 cho `LN_VARIANCE` vì các phép trừ và cộng dùng chung khối `faddfsub` bị giới hạn. Nguồn `9e15728` dùng `d = x + (-mean)` và `fadd limit=2`; lần tổng hợp mới xác nhận `LN_MEAN` và `LN_VARIANCE` đều đạt II=8, không còn HLS 200-885. So sánh từng bit trên cả 5 tensor kiểm thử của baseline và optimized khớp với `37e3fa8`. Xem [báo cáo mới](KET_QUA_HLS_9e15728.md).

Trong lúc C simulation, dùng `sqrtf`; khi tổng hợp, dùng `hls::sqrtf`. Vitis chọn nhánh `__SYNTHESIS__` để tạo phần cứng toán học.

### `pointwise_expand` — mở rộng 96 lên 384 kênh

```text
P[o] = b1[o] + Σ_i W1[o,i] * N[i],  i=0..95, o=0..383
```

Đây là một lớp linear tại mỗi pixel, tương đương convolution 1×1. `g` chọn nhóm `CN_LANES` kênh đầu ra (`ob = g*CN_LANES`); mỗi lượt `i` đọc một kênh đầu vào và nhân với trọng số của các kênh đầu ra đang xử lý. Không trộn các pixel lân cận. Trong DDR, ma trận trọng số lưu theo `[output_channel][input_channel]`; cách sắp xếp trong chip xem mục 7.

### `gelu_scalar` và `gelu_vector` — phi tuyến

```text
GELU(x) = 0.5*x*(1 + erf(x/sqrt(2)))
```

`gelu_vector(in, out)` áp dụng GELU cho 384 phần tử, đọc và ghi hai mảng riêng. Bản cũ ghi đè tại chỗ làm HLS thấy phụ thuộc giả giữa các lần lặp (II=14) và kéo dài đường găng. Mô hình chuẩn tính công thức `erf` bằng `double`. Phần cứng mặc định dùng **bảng tra 4.096 điểm GELU(−8 + i/256), i=0..4095, nội suy tuyến tính** giữa hai điểm gần nhất. Khi x≤−8 trả 0; khi x thuộc đoạn cuối [8−1/256, ∞) trả x, vì tại đó GELU(x) và x lệch nhau dưới 1e-14. Đúng 4.096 từ vừa 8 BRAM18; bảng 4.097 từ cũ bị làm tròn lên 16 BRAM18. Đây là xấp xỉ GELU được kiểm tra sai số, không phải ReLU. Bảng do `generate_gelu_lut.py` tạo ngoại tuyến bằng `0.5*x*erfc(-x/sqrt(2))` (tránh triệt tiêu số khi x âm lớn) và lưu trong `gelu_lut.inc`; không tính `erf` để tạo bảng lúc chạy FPGA.

`position=(x+8)*256`, phần nguyên là chỉ số bảng, phần lẻ là hệ số nội suy. Hàm trả `table[index] + fraction*(table[index+1]-table[index])`. Test quét 40.001 điểm trên [−10,10] so sánh với `erf`, và test end-to-end vẫn so với mô hình chuẩn GELU gốc. Kết quả quét là bằng chứng trên các mẫu, không phải chứng minh sai số cho mọi số thực.

Có thể biên dịch `CN_GELU_LUT=0` để dùng `erff`/`hls::erff` trực tiếp. Bản đó dùng nhiều tài nguyên trên Vitis HLS 2021.2; không dùng kết quả tài nguyên của bản LUT để mô tả bản `erf`.

### `pointwise_project` — nén 384 về 96 kênh

```text
Q[o] = b2[o] + Σ_i W2[o,i] * GELU(P[i]), i=0..383, o=0..95
```

Cách nhân ma trận giống khối mở rộng nhưng chiều ma trận ngược lại. Phải đưa về 96 kênh để cộng được với nhánh residual.

### `residual_pixel` — Layer Scale và nhánh tắt

```text
Y[c] = X[c] + scale[c] * Q[c]
```

`skip` giữ vector đầu vào gốc tại cùng tọa độ. Nhánh residual giữ thông tin đầu vào khi đi qua toàn khối. Trong kiểm thử, `scale` có giá trị đủ lớn để lỗi của nhánh tính toán không bị che bởi hệ số rất nhỏ.

### `convnext_top` — điều phối bộ nhớ và các mô-đun

Hàm top thực hiện ba phần:

1. Nạp trọng số từ `params` vào mảng cục bộ một lần mỗi lần gọi IP.
2. Nạp các hàng ảnh vào bộ đệm vòng 7 hàng. Trước khi xử lý hàng y, nạp hàng y+3. Hàng ảnh r nằm tại `rows[r % 7]`; các hàng cần thiết cho cửa sổ 7×7 luôn đã được nạp. Kiểm tra biên trong depthwise xử lý padding.
3. Với từng pixel, lấy `skip`, gọi các mô-đun theo sơ đồ và ghi 96 kết quả ra DDR.

Bộ đệm không lưu tensor trung gian `[32,32,384]`. Tại một thời điểm chỉ có vector 384 phần tử của một pixel. Các hàng hợp lệ được nạp lại mỗi lần gọi; test hai frame với trọng số khác nhau kiểm tra lỗi do dữ liệu cũ trong mảng `static`.

`m_axi` tạo cổng master đọc/ghi DDR. `s_axilite` tạo thanh ghi địa chỉ buffer và điều khiển start/done. `gmem0` dùng cho input/output; `gmem1` dùng cho tham số. HLS không tự nối các cổng này vào DDR của Zynq; Vivado block design thực hiện việc đó.

## 4. Định dạng trọng số

Các offset dưới đây tính theo **phần tử float**, không phải byte; địa chỉ byte bằng offset nhân 4. Tổng cộng **79.296 float = 317.184 byte**.

| Nhóm tham số | Shape | Offset | Số float |
|---|---|---:|---:|
| DW weight | `[96][7][7]` | 0 | 4.704 |
| DW bias | `[96]` | 4.704 | 96 |
| LN gamma | `[96]` | 4.800 | 96 |
| LN beta | `[96]` | 4.896 | 96 |
| PW1 weight | `[384][96]` | 4.992 | 36.864 |
| PW1 bias | `[384]` | 41.856 | 384 |
| PW2 weight | `[96][384]` | 42.240 | 36.864 |
| PW2 bias | `[96]` | 79.104 | 96 |
| Layer Scale | `[96]` | 79.200 | 96 |

Input và output mỗi tensor cần 393.216 byte. Bộ đệm 7 hàng cần `7*32*96*4 = 86.016 byte`. Chỉ riêng trọng số và bộ đệm hàng đã khoảng 394 KiB, chưa kể vector, AXI FIFO và cách chia bank. Phải kiểm tra BRAM thực sự trong báo cáo; kích thước mảng không trực tiếp bằng số BRAM do HLS còn phân bố bộ nhớ và thêm logic.

## 5. Testbench và cách đọc kết quả

Mô hình chuẩn `reference` dùng `double`, đọc trực tiếp theo tọa độ ảnh, cộng tuần tự và không gọi các hàm tính toán của DUT. Vì vậy có thể phát hiện lỗi bộ đệm vòng, indexing, chia kênh và thứ tự lớp.

Các kiểm thử gồm: LayerNorm khi phương sai bằng 0 và với đầu vào ±a xen kẽ có đáp án giải tích; GELU trên đoạn −10 đến 10; frame ngẫu nhiên; đầu vào bằng 0 với bias khác 0; xung ở hai góc để kiểm tra padding; frame thứ hai thay cả đầu vào và trọng số; đặt Layer Scale bằng 0 để kiểm tra identity. Mọi phần tử đầu ra được so sánh và kiểm tra NaN/Inf.

Điều kiện chấp nhận cho một phần tử là:

```text
abs(actual - expected) <= 2e-5 + 2e-5 * abs(expected)
```

Sai số thực tế khoảng 1,5e-6, nên ngưỡng còn dư khoảng 10 lần mà vẫn đủ chặt để lộ lỗi đánh chỉ số. Testbench in `max_abs`, RMSE và số phần tử sai, trả mã lỗi khác 0 nếu không đạt. Đây là kiểm tra chức năng số học với dữ liệu giả lập, chưa đánh giá accuracy của một mô hình đã huấn luyện. Sai số khi đổi thứ tự cộng `float` là bình thường và phải nằm trong ngưỡng kiểm chứng.

Chạy trên CPU bằng PowerShell tại thư mục này:

```powershell
.\run_cpu.ps1
```

Script chạy năm cấu hình: `CN_OPT=0` và `CN_OPT=1` ở kích thước đề, hai bản ở kích thước smoke C=8, H=5, W=6, và bản `CN_GELU_LUT=0`. Trình biên dịch là `g++` tìm thấy trong PATH (nếu không có thì thử `C:\Strawberry\c\bin\g++.exe`). Nguồn và file chạy được chép vào `<thư mục build>\cpu`; thư mục build mặc định là biến môi trường `CONVNEXT_BUILD_ROOT`, nếu không đặt thì là `C:\convnext_hls_build`. Dùng đường dẫn ngắn, ASCII vì bộ công cụ cũ trên Windows có thể lỗi với tên thư mục có dấu. Có thể đổi `-Compiler` và `-BuildRoot`.

## 6. Chạy Vitis HLS 2021.2

Chip mặc định là **xc7z020clg400-1**, ràng buộc HLS **25 ns tương ứng mục tiêu 40 MHz**. Đây là lựa chọn cấu hình để thử tổng hợp, không phải thông tin bo được đề xác định. Đổi `-Part` theo chip thật trên bo của bạn. Kết quả tổng hợp mới nhất ước lượng bản optimized đạt chu kỳ 18,25 ns, nhưng đây chưa phải kết quả timing sau implementation. Xem [kết quả nguồn commit 9e15728](KET_QUA_HLS_9e15728.md); các báo cáo `KET_QUA_GUI_37e3fa8.md`, `KET_QUA_KIEM_CHUNG.md` và `PHAN_TICH_HLS_20261130.md` lưu số liệu của các lần trước.

Tham số `-ClockNs` đổi chu kỳ yêu cầu. Ví dụ `-ClockNs 20` tổng hợp cho mục tiêu 50 MHz; sau đó cần cấu hình clock phần cứng tương ứng và kiểm tra timing implementation. Clock yêu cầu là ràng buộc đầu vào, không phải kết quả bảo đảm đạt được.

```powershell
# C simulation đủ kích thước đề
.\run_hls.ps1 -Mode csim

# Tổng hợp bản cơ sở và bản tối ưu
.\run_hls.ps1 -Mode synth -Variant baseline
.\run_hls.ps1 -Mode synth -Variant optimized

# Co-simulation nhanh C=8,H=5,W=6; không thay thế kiểm chứng kích thước đề
.\run_hls.ps1 -Mode smoke

# Co-simulation đầy đủ C=96,H=W=32; có thể chạy lâu
.\run_hls.ps1 -Mode cosim

# Đóng gói IP, hoặc chạy thêm Vivado implementation của riêng IP
.\run_hls.ps1 -Mode export
.\run_hls.ps1 -Mode impl
```

`run_hls.ps1` chép source vào thư mục ASCII rồi chạy `run_hls.tcl`. Script kiểm tra marker thành công vì launcher `.bat` của một số phiên bản không truyền đúng mã thoát khi Tcl có lỗi. `csim`, `synth`, `cosim` và `smoke` chạy C simulation trước; `export` và `impl` bỏ qua bước này. Thêm `-SkipCsim` để bỏ C simulation khi chỉ cần tổng hợp nhanh, nhưng khi đó `collect_reports.py` sẽ không nhận kết quả tổng hợp. `smoke` dùng thư mục staging `optimized_smoke` và project riêng để không ghi đè log và cấu hình 96 kênh.

Sau khi tổng hợp baseline, optimized và chạy smoke, `python collect_reports.py` chép báo cáo vào `reports/`, kiểm tra SHA-256 của source và sinh lại `KET_QUA_KIEM_CHUNG.md` hoàn toàn từ số liệu của công cụ.

Vị trí mặc định:

```text
C:/convnext_hls_build/optimized/project_optimized/solution1/
  csim/report/                  C simulation
  syn/report/convnext_top_csynth.rpt
  syn/report/convnext_top_csynth.xml
  syn/verilog/                  Verilog do HLS sinh
  syn/vhdl/                     VHDL do HLS sinh
  sim/report/                   Kết quả co-simulation, nếu đã chạy
  impl/ip/                      IP export, nếu đã chạy thành công
```

Đọc thêm `vitis_hls.log` ở thư mục staging khi có lỗi. Tổng hợp có thể tạo RTL dù tài nguyên vượt chip; cần xem báo cáo rồi mới kết luận có thể triển khai.

## 7. Tối ưu được đưa vào code

| Biện pháp | Ý nghĩa và đánh đổi |
|---|---|
| Bộ đệm vòng 7 hàng | Mỗi phần tử input được đọc DDR một lần; tốn bộ nhớ trong chip |
| Cache trọng số | Tái sử dụng trọng số cho 1.024 pixel, giảm lưu lượng DDR; tốn BRAM |
| `UNROLL` 4 lane | Tính bốn kênh đầu ra song song; tăng phép nhân/cộng và cổng bộ nhớ |
| `ARRAY_PARTITION` | Depthwise/bộ đệm chia 4 bank; trọng số pointwise chia theo lane, mỗi lane gồm phần lo 2^k và phần hi nhỏ để vừa kích thước BRAM |
| 8 tổng con với chỉ số tĩnh, II=8 cho mỗi 8 đầu vào | Trung bình một phép nhân-cộng mỗi chu kỳ mỗi lane dù bộ cộng float có độ trễ nhiều chu kỳ; `ALLOCATION` giới hạn số bộ nhân/cộng; cộng tổng con theo cây |
| `PIPELINE II=1` | Yêu cầu khởi động vòng lặp mỗi chu kỳ; II thực tế phụ thuộc lịch của HLS |
| Xử lý từng pixel | Giảm bộ nhớ tensor trung gian; các lớp vẫn được gọi tuần tự |
| GELU LUT có nội suy | Tránh khối `erf` lớn, thêm ROM 16 KiB (8 BRAM18) và sai số xấp xỉ nhỏ được đo |
| Nạp tham số theo vùng liên tục | Mỗi vector tham số là một vòng đọc tuần tự, burst AXI không bị cắt |

`baseline` dùng một lane, một tổng tích lũy và bỏ các pragma tối ưu có điều kiện. Hai bản đều dùng GELU LUT, cache trọng số, bộ đệm hàng và cùng cách lưu trọng số pointwise; đây là so sánh tác dụng của unroll, các chia bank bổ sung và pipeline trên cùng nền tảng bộ nhớ.

Trong DDR, ma trận vẫn lưu liên tiếp `[output][input]`. Trong chip, kênh đầu ra `o` thuộc lane `l = o % CN_LANES`, địa chỉ trong lane là `(o / CN_LANES) * số_kênh_vào + i`. Nhờ vậy mỗi lane đã unroll đọc bộ nhớ của chính nó với chỉ số bank cố định: không có phép chia/modulo và không có mux chọn bank lớn. Mỗi ma trận có 36.864 số float, tức 9.216 số mỗi lane. Báo cáo HLS cho thấy Vitis làm tròn độ sâu BRAM lên lũy thừa hai (ví dụ `dw_w` 1.176 từ chiếm 4 BRAM18), nên mỗi lane được tách thành `w_lo` 8.192 từ và `w_hi` 1.024 từ: 16 + 2 = 18 BRAM18 mỗi lane, 72 BRAM18 mỗi lớp, bằng cách chia 9 bank trước đây. `CN_LO_WORDS`, `CN_HI_WORDS` tự tính khi đổi kích thước; nếu không cần phần hi, mảng hi chỉ còn 1 ô không dùng.

Phiên bản trước dùng `partial[i % 8]` với vòng II=1. Chỉ số động khiến HLS coi khoảng cách phụ thuộc là 1 và chỉ đạt II=3. Pragma `DEPENDENCE ... dependent=true` để sửa việc này bị Vitis HLS 2021.2 bỏ qua trong file C++ (cảnh báo HLS 207-5551 tại chữ `true`), còn bỏ `dependent` thì công cụ mặc định là `false`, tức xóa một phụ thuộc có thật. Vì vậy code hiện tại không dùng pragma này nữa: vòng lặp đọc 8 đầu vào mỗi lượt với `PIPELINE II=8`, vòng trong unroll gửi đầu vào `i0+s` vào tổng con `s` cố định. Mỗi tổng con chỉ được cập nhật một lần mỗi 8 chu kỳ, lâu hơn độ trễ bộ cộng, nên HLS tự chứng minh được lịch. Thứ tự cộng của baseline không đổi. `#pragma HLS ALLOCATION operation instances=fmul/fadd limit=4` yêu cầu các slot dùng chung 4 bộ nhân và 4 bộ cộng thay vì tạo 32 bộ; cần xem log để chắc pragma này không bị bỏ qua và số DSP/LUT hợp lý. `static_assert` bảo đảm các hằng số II và `limit` vẫn khớp với `CN_ACC`, `CN_K` và `CN_LANES`.

`INLINE off` giữ mô-đun để dễ xem báo cáo. Script tắt tự pipeline vòng lặp nhằm làm rõ phép so sánh.

Chưa thêm `DATAFLOW`: các lớp hiện xử lý tuần tự theo pixel. Muốn chồng các lớp cần thiết kế stream/FIFO và lịch đọc ghi tương ứng, rồi kiểm tra deadlock và tài nguyên. Không thể chỉ thêm một pragma và mặc định cho rằng toàn chuỗi chạy song song.

Với phép đếm kernel đầy đủ kể cả zero padding, mỗi frame có khoảng **80,3 triệu MAC** cho ba convolution; hai pointwise chiếm khoảng **94%**. Code bỏ phép nhân với phần ngoài ảnh nên số MAC depthwise thực thi ít hơn phép đếm trên. Đọc số chu kỳ từ HLS để đánh giá thay vì chia số MAC cho bốn rồi coi đó là latency.

Nếu tài nguyên/timing chưa đạt, các hướng tiếp theo là giảm số lane, chia tile trọng số, chia sẻ toán tử, hoặc dùng `ap_fixed` kèm phân tích miền giá trị và sai số. Những thay đổi này cần kiểm chứng lại; bộ mã hiện tại giữ `float` để làm mốc đúng chức năng.

## 8. Triển khai Zynq và đo thực tế

Sau khi `export` thành công:

1. Trong Vivado, tạo project đúng part/board, thêm thư mục IP vào IP repository. Tạo block design với ZYNQ7 Processing System, chạy cấu hình DDR theo bo.
2. Thêm `convnext_top`. Nối `s_axi_control` vào cổng PS `M_AXI_GP0` qua AXI interconnect. Bật hai cổng `S_AXI_HP` trên PS, nối `m_axi_gmem0` và `m_axi_gmem1` của IP tới các cổng đó qua interconnect/SmartConnect phù hợp.
3. Nối clock và reset hợp lệ cho toàn miền AXI/IP và Processor System Reset. Có thể đặt mục tiêu FCLK_CLK0 **40 MHz** để bắt đầu implementation; kết quả HLS 18,25 ns chỉ là ước lượng và cần kiểm tra timing sau implementation trước khi chạy trên bo. Cấp address map cho thanh ghi điều khiển và bảo đảm hai master IP truy cập được vùng DDR. Chạy Validate Design.
4. Generate Output Products, tạo HDL wrapper, chạy synthesis, implementation và bitstream. Kiểm tra tài nguyên và timing của **toàn hệ thống**, không chỉ riêng IP. Export hardware XSA có bitstream.
5. Trong Vitis, tạo platform/BSP bare-metal cho Cortex-A9 từ XSA và ứng dụng C++. Thêm `convnext.h`, `convnext.cpp`, `test_convnext.cpp`, `zynq_driver.h` và `gelu_lut.inc` cùng thư mục. Bật C++11, macro `CN_ON_ZYNQ`, và liên kết thư viện toán `m` nếu BSP yêu cầu. Không đưa `run_hls.tcl` vào ứng dụng.
6. Bảo đảm `.bss`, `.data`, heap/stack nằm trong DDR đủ lớn; đặt stack ít nhất 64 KiB vì mô hình chuẩn dùng các vector `double` cục bộ. Có thể đặt heap 1 MiB cho ứng dụng/BSP. Sửa `CN_DEVICE_ID` nếu tên instance không sinh macro `XPAR_CONVNEXT_TOP_0_DEVICE_ID`. Driver HLS đã sinh tên setter `Set_input_r`, `Set_params`, `Set_output_r`; kiểm tra lại nếu đổi tên cổng hoặc phiên bản công cụ.
7. Program FPGA, chạy ứng dụng và xem UART. Cùng testbench sẽ gửi dữ liệu qua AXI tới FPGA thay vì gọi top trên CPU, rồi so sánh với mô hình chuẩn `double` trên ARM. Các unit test LN/GELU vẫn là test CPU; kiểm tra end-to-end mới chạy IP.

`zynq_driver.h` flush cache của các buffer trước khi chạy, ghi địa chỉ DDR, bật IP, đợi `ap_done` có timeout 300 giây, invalidate cache đầu ra rồi đo thời gian bằng `XTime`. Các buffer căn hàng 64 byte. Bộ nhớ/địa chỉ này dành cho bare-metal; ứng dụng Linux cần cơ chế cấp phát DMA phù hợp.

Thời gian in trên UART bao gồm đọc DDR và nạp trọng số trong IP, chưa bao gồm sinh dữ liệu, mô hình chuẩn và thao tác cache phía CPU. Để tính tăng tốc, đo thêm phần phần mềm tương đương trên cùng ARM, cùng đầu vào, cùng phạm vi thời gian. Không dùng thời gian GCC trên PC để kết luận tăng tốc so với ARM.

**Driver và quy trình bo là mã/hướng dẫn chuẩn bị tích hợp; chỉ có thể xác nhận chạy bo sau khi có phần cứng và XSA tương ứng.** `impl` trong HLS chỉ triển khai riêng IP; nó không thay cho block design PS/PL và demo trên bo.

## 9. Ghi kết quả vào báo cáo

Đối chiếu `baseline` và `optimized`: part, clock yêu cầu, clock ước lượng, latency min/max, II của các vòng chính, BRAM, DSP, LUT, FF và sai số. Dùng `latency_cycles * clock_period_ns` để ước lượng thời gian từ báo cáo; ghi rõ nếu dùng clock yêu cầu. Chỉ dùng clock thực tế đạt được sau implementation để kết luận timing phần cứng.

Sau Vivado implementation của toàn hệ thống, bổ sung utilization, WNS, clock thực đạt và thời gian đo trên bo. Nếu WNS âm tại clock đã đặt, không được báo thiết kế đạt tần số đó. Xem [kết quả mới nhất](KET_QUA_HLS_9e15728.md) để biết chính xác những bước đã thực sự chạy; không tự điền số đo cho các bước chưa chạy.

## 10. Tài liệu đối chiếu

- Đề và mẫu báo cáo: `D:/Download/Y2627I_Final_Project.docx`, đặc biệt Hình 1 và mục Yêu cầu.
- Liu và cộng sự, [A ConvNet for the 2020s](https://arxiv.org/abs/2201.03545).
- [Mã ConvNeXt của tác giả](https://github.com/facebookresearch/ConvNeXt/blob/main/models/convnext.py): đối chiếu thứ tự lớp, epsilon, Layer Scale và residual. Bộ mã HLS trong thư mục này được viết cho bài tập, không chép triển khai Python của tác giả.
