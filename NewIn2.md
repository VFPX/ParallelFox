# New in 2
### New Features in ParallelFox 2.0

Several features have been added with the release of ParallelFox 2.0:

**In-process Workers**

ParallelFox typically uses out-of-process EXEs for the workers. Version 2.0 includes the option to use in-process workers via a multi-threaded DLL.  See [out_vs_in_process.prg](examples/out_vs_in_process.PRG).

**Single-command event handler**

ParallelFox 2.0 allows a single command to be passed as a string to the second parameter of BindEvent(), rather than requiring an object as the event handler.  See [complete_command.prg](examples/complete_command.prg).

**Reg-Free COM**

ParallelFox 2.0 includes the option to use “reg-free COM”, which means it can launch your workers without registering ParallelFox.exe.  See [regfreecom.prg](examples/regfreecom.prg).

**Named Instances**

ParallelFox 2.0 includes the ability to have separate named instances.  Each instance is completely independent and has a separate queue with its own set of workers and events. See [multiple_instances.prg](examples/multiple_instances.prg).

**Temporary Tables**

ParallelFox 2.0 introduces Parallel.CreateTempTable() to create a temporary table from a cursor in the main process/thread.  That table can be opened in workers using Worker.OpenTempTable(). See [validate_batch.prg](examples/validate_batch.prg).


**Process Cancellation**

ParallelFox 2.0 adds the ability to cancel parallel processing that is currently in progress. See [validate_cancel.prg](examples/validate_cancel.prg).

### Southwest Fox 2023

A session on ParallelFox 2.0 was presented at Southwest Fox 2023 that provides more details on new features. 

- [White Paper](swfox_2023/Leach_ParallelFox.pdf)
- [Slides](swfox_2023/Leach_ParallelFox.pptx)
- [Video](https://youtu.be/SraJGd-rD0w?si=sNiur67TgggPr2qB)

## New Features in ParallelFox 2.1
Special thanks to Toni Koehler for submitting several enhancements and fixes for this release:

- Added Southwest Fox 2023 whitepaper, slides, and link to video to this page (see above).
- Added support for reg-free COM when using in-process workers. Simply distribute dmult.dll.manifest file in same folder as dmult.dll and parallelfoxmt.dll.
- Check worker health during Parallel.Wait() and handle crashed workers.
- Added worker number inside worker for debugging/error handling purposes.
- Wait for ParallelFox.EXE to start when using reg-free COM.
- Several other fixes. 

**Full Changelog**: https://github.com/VFPX/ParallelFox/compare/v2.0...v2.1