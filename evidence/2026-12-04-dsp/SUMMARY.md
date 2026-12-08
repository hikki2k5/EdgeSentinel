# Revised DSP minimal C11 DSP verification

- Pure C11 library compiled with C11 extensions off and warnings-as-errors.
- Deterministic FFT/IFFT, sine-bin, FIR, SNR, alias/size/nonfinite tests: 5/5 PASS.
- Affected Debug regression: 40/40 PASS. ASan+UBSan: DSP 5/5 and network 1/1 PASS.
- Valgrind DSP: 5/5 PASS, 0 errors, all heap blocks freed.
- Release benchmark, 256 samples × 20,000 iterations, three runs:
  FFT 3.18–3.43 µs/call; FIR 1.06–1.17 µs/call; checksum 127.212 each run.
- ARM64 cross-build and QEMU network integration: PASS.
- Qt/QML lint/build and actual WSLg processed waveform/spectrum rendering: PASS.

Raw logs, benchmark JSONL, and the genuine HMI screenshot are retained in this directory.
