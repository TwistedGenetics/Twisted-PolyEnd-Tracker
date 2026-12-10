Build H — Engineering Review and Final Optimisation
Build H (573a619) has passed initial owner hardware validation.
Important clarification: The owner deliberately increased reverb decay times and changed reverb algorithms during testing, as requested. Build H was therefore subjected to different and potentially more demanding processing conditions than Build G.
Hardware results

* 198,006 audio blocks.
* 574.75 seconds of recorded operation.
* Average playback CPU: 60.3%.
* Peak CPU: 93.8%, compared with 99.6% on Build G.
* Maximum interrupt hold: 2.37 ms.
* Zero new recorded processor faults.
* Zero audio deadline overruns.
* Zero late callbacks.
* Zero allocation failures.
* Zero streaming underruns.

Accept Build H's initial hardware validation. Do not request a repeat test.
Remaining engineering priorities

1. Sequencer optimisation
   * The sequencer consumed 399.6 µs during the slowest playback block and reached 494.3 µs during another recorded window.
   * Investigate redundant calculations, event processing, memory access and cache efficiency.
   * Preserve timing accuracy, groove, microtiming, MIDI and all sequencer functionality.
2. Remaining DSP optimisation
   * Prioritise worst-case CPU consumption.
   * Investigate remaining unnecessary processing.
   * Preserve original audio behaviour.
   * Maintain ARM bit-exact validation.
3. Memory optimisation
   * Recover additional fast instruction memory where practical.
   * Do not reduce sample capacity or heap allocation.
   * Retain the existing 720 MHz processor clock.
4. Production firmware preparation
   * Consolidate all accepted stability and performance improvements.
   * Remove developer profiling overhead from the production candidate.
   * Retain essential crash diagnostics and recovery functionality.
   * Keep the diagnostic build available separately.
   * Keep CRAFTY Eco mode deferred pending owner approval.

Development instructions
Use parallel development where practical. Minimise GitHub Actions consumption, unnecessary documentation and repeated owner testing.
Do not pursue diminishing returns indefinitely. We have made meaningful improvements to stability, responsiveness and processing efficiency, although the original 20–30% overall CPU reduction target remains unverified.
Complete the remaining practical optimisations and move towards a production-ready firmware candidate so we can resume new feature development.
Proceed.
