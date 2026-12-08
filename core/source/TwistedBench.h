// Twisted: benchmark project builder and runner (Performance Recovery Programme, P6).
//
// Developer profiling builds only (TWISTED_PERF). Started by /PerfBench/RUN.txt on the
// SD card. It builds the benchmark projects with the firmware's own project, sample
// import and save code (so the files are valid by construction and identical in
// content on every unit), then opens and plays each one for the planned time, so the
// profiler writes one labelled report per run to /TwistedPerf.txt. Progress goes to
// /PerfBench/RunLog.txt. When it has finished, RUN.txt is renamed to DONE.txt.
#ifndef SOURCE_TWISTEDBENCH_H_
#define SOURCE_TWISTEDBENCH_H_

#if defined(TWISTED_PERF) && !defined(TWISTED_NO_BENCH)
// Main loop, between the file manager's update and the interface's update
void twistedBenchUpdate();
#else
inline void twistedBenchUpdate() {}
#endif

#endif /* SOURCE_TWISTEDBENCH_H_ */
