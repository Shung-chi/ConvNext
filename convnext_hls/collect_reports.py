"""Copy actual HLS reports, record which sources produced them, and rewrite
KET_QUA_KIEM_CHUNG.md from the numbers in those reports and logs.

Nothing in the generated document is typed by hand: dates, part, clock,
latency, resources and simulation errors are read from the tool outputs.
"""
import argparse
import datetime
import hashlib
import os
import re
import shutil
from pathlib import Path
from xml.etree import ElementTree as ET

SOURCES = ('convnext.cpp', 'convnext.h', 'gelu_lut.inc', 'test_convnext.cpp')


def default_build_root():
    env = os.environ.get('CONVNEXT_BUILD_ROOT')
    if env:
        return Path(env)
    return Path(os.environ.get('SystemDrive', 'C:') + '/') / 'convnext_hls_build'


parser = argparse.ArgumentParser()
parser.add_argument('--build-root', type=Path, default=default_build_root())
parser.add_argument('--smoke-stage', type=Path, default=None,
                    help='staging folder of the smoke run (default: <build-root>/optimized_smoke)')
args = parser.parse_args()
smoke_stage = args.smoke_stage or args.build_root / 'optimized_smoke'

here = Path(__file__).resolve().parent
dest = here / 'reports'
dest.mkdir(exist_ok=True)


def sha256(path):
    """SHA-256 of the file with CRLF normalized to LF, so the manifest does
    not depend on how git checked the file out (core.autocrlf)."""
    return hashlib.sha256(path.read_bytes().replace(b'\r\n', b'\n')).hexdigest()


def vn_number(value):
    """1.415e-06 -> 1,415e-6 (Vietnamese decimal comma)."""
    mantissa, exponent = f'{value:.3e}'.split('e')
    return f"{mantissa.replace('.', ',')}e{int(exponent)}"


FRAME = re.compile(r'^(?P<name>.+?)\s+(?P<status>PASS|FAIL)\s+max_abs=(?P<err>\S+)')
GELU = re.compile(r'GELU versus erf: max_abs=(?P<err>\S+)')


def parse_testbench(text, source):
    if 'ALL TESTS PASSED' not in text:
        raise SystemExit(f'{source}: testbench did not report ALL TESTS PASSED')
    frames = {}
    gelu = None
    for line in text.splitlines():
        m = FRAME.match(line.strip())
        if m and not m.group('name').startswith('module'):
            frames[m.group('name')] = float(m.group('err'))
        m = GELU.search(line)
        if m:
            gelu = float(m.group('err'))
    if not frames:
        raise SystemExit(f'{source}: no end-to-end test lines found')
    return frames, gelu


def check_sources(stage, label, manifest):
    for name in SOURCES:
        digest = sha256(here / name)
        if digest != sha256(stage / name):
            raise SystemExit(f'{label}: stale source {name}; rerun HLS with the current files')
        manifest.append(f'{label} {name} SHA256={digest}')


rows, manifest, timing_notes, csim_notes = [], [], [], []
part = None
gelu_error = None
for variant in ('baseline', 'optimized'):
    stage = args.build_root / variant
    marker = stage / f'synth_{variant}.ok'
    if not marker.exists():
        raise SystemExit(f'{variant}: synthesis has not completed ({marker})')
    if 'csim=1' not in marker.read_text(encoding='utf-8', errors='replace'):
        raise SystemExit(f'{variant}: synthesis ran with -SkipCsim; rerun without it')
    check_sources(stage, variant, manifest)
    solution = stage / f'project_{variant}' / 'solution1'
    for suffix in ('xml', 'rpt'):
        path = solution / 'syn/report' / f'convnext_top_csynth.{suffix}'
        shutil.copy2(path, dest / f'{variant}_csynth.{suffix}')
    shutil.copy2(stage / 'vitis_hls.log', dest / f'{variant}_hls.log')
    csim_logs = sorted((solution / 'csim/report').glob('*.log'))
    if not csim_logs:
        raise SystemExit(f'{variant}: no C simulation log in {solution / "csim/report"}')
    for path in csim_logs:
        shutil.copy2(path, dest / f'{variant}_{path.name}')
    frames, gelu = parse_testbench(
        '\n'.join(p.read_text(encoding='utf-8', errors='replace') for p in csim_logs), variant)
    if gelu is not None:
        gelu_error = gelu if gelu_error is None else max(gelu_error, gelu)
    worst = max(frames.values())
    csim_notes.append(f'- {variant}: max_abs lớn nhất của đầu ra toàn khối {vn_number(worst)} '
                      f'trên {len(frames)} test end-to-end.')

    root = ET.parse(dest / f'{variant}_csynth.xml').getroot()

    def get(path):
        value = root.findtext(path)
        if value is None:
            raise SystemExit(f'Missing XML field: {path}')
        return value

    part = get('UserAssignments/Part')
    target = float(get('UserAssignments/TargetClockPeriod'))
    timing = float(get('PerformanceEstimates/SummaryOfTimingAnalysis/EstimatedClockPeriod'))
    if timing > target:
        timing_notes.append(f'- {variant}: chu kỳ ước lượng {timing:.3f} ns lớn hơn mục tiêu {target:.2f} ns; chưa đạt clock yêu cầu. Fmax ước lượng khoảng {1000/timing:.2f} MHz, chưa được xác nhận bằng implementation.')
    else:
        timing_notes.append(f'- {variant}: chu kỳ ước lượng {timing:.3f} ns nằm trong mục tiêu {target:.2f} ns ở mức HLS; vẫn cần kiểm tra implementation.')
    latency = int(get('PerformanceEstimates/SummaryOfOverallLatency/Worst-caseLatency'))
    resources = [get(f'AreaEstimates/Resources/{k}') for k in ('BRAM_18K', 'DSP', 'FF', 'LUT')]
    available = [get(f'AreaEstimates/AvailableResources/{k}') for k in ('BRAM_18K', 'DSP', 'FF', 'LUT')]
    rows.append(f'| {variant} | {target:.2f} | {timing:.3f} | {latency:,} | ' + ' | '.join(resources) + ' |')

today = datetime.date.today()
table = '\n'.join(rows)
gelu_line = (f'- GELU LUT: max_abs {vn_number(gelu_error)} so với erf tại 40.001 điểm lấy mẫu trên [−10,10].\n'
             if gelu_error is not None else '')
text = f'''# Kết quả kiểm chứng ngày {today.day} tháng {today.month} năm {today.year}

Tệp này do `collect_reports.py` sinh từ báo cáo và log của công cụ. Mã nguồn được kiểm tra bằng Vitis HLS 2021.2. Hai bản đều dùng C=96, H=W=32, float, GELU LUT và chip {part}. Clock yêu cầu được ghi riêng trong bảng. Các số dưới đây lấy từ báo cáo tổng hợp, chưa phải số đo trên bo.

## C simulation

Cả baseline và optimized đạt toàn bộ kiểm thử trên C simulator của Vitis HLS. Không có phần tử sai theo ngưỡng testbench.

{chr(10).join(csim_notes)}
{gelu_line}
## HLS synthesis

| Bản | Chu kỳ yêu cầu ns | Chu kỳ ước lượng ns | Latency max chu kỳ | BRAM 18K | DSP | FF | LUT |
|---|---:|---:|---:|---:|---:|---:|---:|
{table}

{chr(10).join(timing_notes)}

Chip có {available[0]} BRAM 18K, {available[1]} DSP, {available[2]} FF và {available[3]} LUT theo báo cáo công cụ. Tổng hợp thành RTL không đồng nghĩa đã place-and-route thành công. Clock ước lượng cũng chưa xác nhận timing thực tế. Các vòng có yêu cầu II=1 có thể đạt II lớn hơn; xem dòng `Pipelining result` trong `reports/*_hls.log`.

Bản chụp báo cáo nằm trong `reports/`. File `reports/source_sha256.txt` xác nhận các source được tổng hợp trùng với bộ mã giao kèm (SHA-256 tính sau khi đổi CRLF thành LF).

## Những bước cần ghi nhận riêng

Chưa chạy co-simulation đầy đủ kích thước 96×32×32. Chưa xác nhận Vivado implementation của toàn hệ thống, bitstream hay demo trên bo Zynq. `zynq_driver.h` là mã chuẩn bị tích hợp, chưa được xác minh trên BSP và bo thật.
'''

smoke_marker = smoke_stage / 'smoke_optimized.ok'
if smoke_marker.exists():
    check_sources(smoke_stage, 'smoke', manifest)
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
    if 'co-simulation finished: PASS' not in filtered:
        raise SystemExit('smoke: co-simulation did not report PASS')
    smoke_frames, _ = parse_testbench(filtered, 'smoke')
    smoke_clock = float(ET.parse(dest / 'smoke_csynth.xml').getroot()
                        .findtext('UserAssignments/TargetClockPeriod'))
    details = ', '.join(f'{name} max_abs {vn_number(err)}' for name, err in smoke_frames.items())
    text += f'''
## C/RTL co-simulation cấu hình nhỏ đã PASS

Chạy XSim với cùng mã tính toán, C=8, H=5, W=6 và CN_TB_QUICK; clock mô phỏng yêu cầu {smoke_clock:g} ns. C post-check đạt: {details}. Xem `reports/smoke_cosim.rpt` và `reports/smoke_postcheck.txt`.

Đây là kiểm chứng cấu hình nhỏ; không chứng minh co-simulation của RTL 96×32×32 và không xác nhận timing vật lý.
'''

(dest / 'source_sha256.txt').write_text('\n'.join(manifest) + '\n', encoding='utf-8')
(here / 'KET_QUA_KIEM_CHUNG.md').write_text(text, encoding='utf-8')
print(table)
