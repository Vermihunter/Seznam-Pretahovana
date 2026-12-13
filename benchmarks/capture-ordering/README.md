# Capture ordering

## Compare revisions

Run the driver on each revision under study using the same compiler and optimization flags. It searches five seeded openings at depth six, first at the opening and again after twelve random placements.

```sh
mkdir -p build
c++ -O3 -std=c++23 -Iinclude benchmarks/capture-ordering/capture_ordering.cpp -o build/capture-ordering
./build/capture-ordering > build/capture-ordering.csv
```

## Read the CSV

Match rows by seed and extra placements. Compare the chosen hole and score, then inspect visited nodes and elapsed milliseconds. Timing depends on the machine and its load.
