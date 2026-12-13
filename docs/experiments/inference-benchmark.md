# Measure model inference

## Run a seeded batch

Benchmark the model's forward pass offline:

```sh
./build-neural/app/nn-benchmark/nn-benchmark --device cpu --batch-size 32 --warmup 10 --repetitions 100 --seed 42
```

## Interpret latency and throughput

Add `--model FILE` to measure a saved checkpoint. Without it, the benchmark uses
the default network initialized with the seed. Each timed forward pass uses the same
seeded batch of synthetic board features already on the device. JSON reports batch
latency in milliseconds and throughput in positions per second. CUDA timings wait
for the device to finish each batch. Model loading, input preparation, and warmup
are outside the measurement.

[Documentation index](../README.md)
