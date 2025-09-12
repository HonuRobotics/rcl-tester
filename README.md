## Benchmark RCL

- Build

```bash
colcon build
```

- Run the test (Nushell is required)

```bash
./scripts/test-pingpong.nu
./scripts/visualize_rtt.py ./_results_pingpong/<LOG_FILE>
```

- Open the box plot comparison ./rtt_comparison.png.
