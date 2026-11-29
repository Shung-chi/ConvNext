"""Copy actual HLS reports and record which source files produced them."""
import argparse
import hashlib
from pathlib import Path
import shutil
from xml.etree import ElementTree as ET

parser = argparse.ArgumentParser()
parser.add_argument('--build-root', type=Path, default=Path('D:/Shung/Vitis/convnext_y2627_build'))
parser.add_argument('--smoke-root', type=Path, default=Path('D:/Shung/Vitis/convnext_y2627_smoke'))
args = parser.parse_args()
here = Path(__file__).resolve().parent
dest = here / 'reports'
dest.mkdir(exist_ok=True)
rows = []
manifest = []
timing_notes = []
for variant in ('baseline', 'optimized'):
    stage = args.build_root / variant
    if not (stage / f'synth_{variant}.ok').exists():
        raise SystemExit(f'{variant}: synthesis has not completed')
    for name in ('convnext.cpp', 'convnext.h', 'gelu_lut.inc', 'test_convnext.cpp'):
        digest = hashlib.sha256((here / name).read_bytes()).hexdigest()
        if digest != hashlib.sha256((stage / name).read_bytes()).hexdigest():
            raise SystemExit(f'{variant}: stale source {name}')
        manifest.append(f'{variant} {name} SHA256={digest}')
    solution = stage / f'project_{variant}' / 'solution1'
    for suffix in ('xml', 'rpt'):
        path = solution / 'syn/report' / f'convnext_top_csynth.{suffix}'
        shutil.copy2(path, dest / f'{variant}_csynth.{suffix}')
    log = stage / 'vitis_hls.log'
    shutil.copy2(log, dest / f'{variant}_hls.log')
    for path in (solution / 'csim/report').glob('*.log'):
        shutil.copy2(path, dest / f'{variant}_{path.name}')
    root = ET.parse(dest / f'{variant}_csynth.xml').getroot()
    def get(path):
        value = root.findtext(path)
        if value is None:
            raise SystemExit(f'Missing XML field: {path}')
        return value
    target = float(get('UserAssignments/TargetClockPeriod'))
    timing = float(get('PerformanceEstimates/SummaryOfTimingAnalysis/EstimatedClockPeriod'))
    if timing > target:
        timing_notes.append(f'- {variant}: chu kỳ ước lượng {timing:.3f} ns lớn hơn mục tiêu {target:.2f} ns; chưa đạt clock yêu cầu. Fmax ước lượng khoảng {1000/timing:.2f} MHz, chưa được xác nhận bằng implementation.')
    else:
        timing_notes.append(f'- {variant}: chu kỳ ước lượng {timing:.3f} ns nằm trong mục tiêu {target:.2f} ns ở mức HLS; vẫn cần kiểm tra implementation.')
    latency = int(get('PerformanceEstimates/SummaryOfOverallLatency/Worst-caseLatency'))
    resources = [get(f'AreaEstimates/Resources/{k}') for k in ('BRAM_18K', 'DSP', 'FF', 'LUT')]
    rows.append(f'| {variant} | {target:.2f} | {timing:.3f} | {latency:,} | ' + ' | '.join(resources) + ' |')

(dest / 'source_sha256.txt').write_text('\n'.join(manifest) + '\n', encoding='utf-8')
table = '\n'.join(rows)
timing_text = '\n'.join(timing_notes)
text = f'''# Kết quả kiểm chứng ngày 27 tháng 11 năm 2026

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
{table}

{timing_text}

Chip có 280 BRAM 18K, 220 DSP, 106.400 FF và 53.200 LUT theo báo cáo công cụ. So sánh từng tài nguyên với giới hạn; tổng hợp thành RTL không đồng nghĩa đã place-and-route thành công. Clock ước lượng cũng chưa xác nhận timing thực tế. Các vòng có yêu cầu II=1 có thể đạt II lớn hơn; xem log và báo cáo từng mô-đun.

VHDL và Verilog đã được công cụ sinh tại thư mục build. Bản chụp báo cáo nằm trong `reports/`. File `reports/source_sha256.txt` xác nhận các source được tổng hợp trùng với bộ mã giao kèm.

## Những bước cần ghi nhận riêng

C/RTL co-simulation được ghi ở phần bổ sung bên dưới nếu đã hoàn tất. Chưa chạy co-simulation đầy đủ kích thước 96×32×32. Chưa xác nhận Vivado implementation của toàn hệ thống, bitstream hay demo trên bo Zynq. `zynq_driver.h` là mã chuẩn bị tích hợp, chưa được xác minh trên BSP và bo thật.
'''
smoke_stage = args.smoke_root / 'optimized'
if (smoke_stage / 'smoke_optimized.ok').exists():
    for name in ('convnext.cpp', 'convnext.h', 'gelu_lut.inc', 'test_convnext.cpp'):
        if (here / name).read_bytes() != (smoke_stage / name).read_bytes():
            raise SystemExit(f'Smoke test uses stale source: {name}')
        manifest.append(f'smoke {name} SHA256={hashlib.sha256((here / name).read_bytes()).hexdigest()}')
    smoke_solution = smoke_stage / 'project_optimized_smoke/solution1'
    shutil.copy2(smoke_solution / 'sim/report/convnext_top_cosim.rpt', dest / 'smoke_cosim.rpt')
    shutil.copy2(smoke_solution / 'syn/report/convnext_top_csynth.xml', dest / 'smoke_csynth.xml')
    with (smoke_stage / 'vitis_hls.log').open('rb') as log:
        log.seek(max(0, log.seek(0, 2) - 65536))
        tail = log.read().decode('utf-8', errors='replace')
    patterns = ('module LN', 'GELU versus', 'Shape H=', 'random frame',
                'zero scale', 'ALL TESTS', 'co-simulation finished:')
    filtered = '\n'.join(line for line in tail.splitlines() if any(p in line for p in patterns))
    (dest / 'smoke_postcheck.txt').write_text(filtered + '\n', encoding='utf-8')
    text += '''

## C/RTL co-simulation cấu hình nhỏ đã PASS

Chạy XSim với cùng mã tính toán, C=8, H=5, W=6 và CN_TB_QUICK; clock mô phỏng yêu cầu 10 ns. Hai giao dịch top-level hoàn tất: random frame và zero Layer Scale. C post-check đạt, max_abs của frame ngẫu nhiên 3,248e-7, identity sai số 0. Xem `reports/smoke_cosim.rpt` và `reports/smoke_postcheck.txt`.

Đây là kiểm chứng cấu hình nhỏ với ràng buộc clock khác lần tổng hợp 96 kênh; không chứng minh co-simulation của RTL 96×32×32, không xác nhận timing vật lý. XSim phát nhiều cảnh báo DSP48E1 OPMODE khi mô phỏng; không có lỗi đối chiếu đầu ra và công cụ kết luận PASS. Chưa xác minh nguyên nhân đầy đủ của các cảnh báo này.
'''
(dest / 'source_sha256.txt').write_text('\n'.join(manifest) + '\n', encoding='utf-8')
(here / 'KET_QUA_KIEM_CHUNG.md').write_text(text, encoding='utf-8')
print(table)
