import fs from 'node:fs';
import crypto from 'node:crypto';

// Parse quoted CSV fields (EVENTS may contain commas); retain raw capture beside
// the JSON report. This reports frame timings, not packaged performance approval.
export function parseRow(line) {
  const fields = []; let field = ''; let quoted = false;
  for (let i = 0; i < line.length; i++) {
    const c = line[i];
    if (c === '"') {
      if (quoted && line[i + 1] === '"') { field += '"'; i++; }
      else quoted = !quoted;
    } else if (c === ',' && !quoted) { fields.push(field); field = ''; }
    else field += c;
  }
  fields.push(field); return fields;
}
const path = process.argv[2];
if (!path) throw new Error('Usage: node tools/summarize-ue-csv.mjs capture.csv [warmupFrames=300]');
const warmup = Number(process.argv[3] ?? 300);
if (!Number.isInteger(warmup) || warmup < 0) throw new Error('Invalid warmup frames');
const bytes = fs.readFileSync(path);
const lines = bytes.toString('utf8').split(/\r?\n/).filter(Boolean);
const columns = parseRow(lines[0]);
const frameIndex = columns.indexOf('FrameTime');
if (frameIndex < 0) throw new Error('FrameTime column missing');
const rows = lines.slice(1).map(parseRow).filter(row => row.length === columns.length && Number.isFinite(Number(row[frameIndex])) && Number(row[frameIndex]) > 0);
const samples = rows.slice(warmup);
if (samples.length < 100) throw new Error('Need at least 100 post-warmup frames');
const metrics = {};
for (const column of ['FrameTime', 'GameThreadTime', 'RenderThreadTime', 'GPUTime']) {
  const index = columns.indexOf(column); if (index < 0) continue;
  const values = samples.map(row => Number(row[index])).filter(Number.isFinite).sort((a, b) => a - b);
  const percentile = p => values[Math.ceil(values.length * p) - 1];
  metrics[column] = { samples: values.length, mean_ms: values.reduce((a, b) => a + b, 0) / values.length,
    p50_ms: percentile(0.5), p95_ms: percentile(0.95), p99_ms: percentile(0.99),
    frames_over_16_67_ms: values.filter(v => v > 16.67).length };
}
console.log(JSON.stringify({ source_csv: path, bytes: bytes.length,
  sha256: crypto.createHash('sha256').update(bytes).digest('hex'), captured_frames: rows.length,
  excluded_warmup_frames: warmup, metrics,
  limitations: ['Editor executable, local machine; no packaged or low-end acceptance.',
    'Record resolution, hardware, other GPU workloads and matching scenario before comparisons.',
    'Boot CSV excludes a fixed warmup frame count, not a controlled combat-phase benchmark.'] }, null, 2));
