Build G (bf83d23, firmware source 89fbe46) hardware logs received.
Results:

* 63,677 audio processing blocks.
* 184.85 seconds recorded operation.
* Main playback average CPU 55%, compared with 61% on Build E.
* Peak CPU 99.6%.
* 167 blocks above 80%.
* Zero new recorded processor faults.
* Zero deadline overruns, late callbacks, allocation failures or streaming underruns.
* Maximum audio interrupt hold 3.52 ms.
* Minimum reported free heap 61,560 bytes.

Initial diagnostic validation passed.
Observed average CPU workload reduction is 9.8%, but workloads are not identical.
Proceed with the mixer exhaustion correction, OD-007 CRAFTY reverb optimisation and further peak CPU reduction.
Prioritise worst-case processing performance.
Preserve audio quality, functionality and sample capacity.
Consolidate remaining improvements. No further incremental owner testing or unnecessary documentation.
