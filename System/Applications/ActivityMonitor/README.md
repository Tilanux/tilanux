# Activity Monitor

The resource selector changes the table columns and the statistics below the
table. Use **View** to switch between Applications, My Processes and All
Processes, inspect individual GPUs or change the sampling interval. Search
filters the current scope. Select a row and press Enter to inspect it.

A process using one logical processor continuously accounts for 100% CPU.
The system graph uses the capacity of all processors. RSS includes shared
pages in each process. PSS divides shared pages among their users. A dash
indicates a missing measurement, including restricted access to process I/O
or memory counters.

Transfer rates require two comparable samples. A device change or counter
reset can interrupt a series. The graph resumes with measured samples.
The memory graph tracks usage. Stall time comes from the kernel's ten-second
memory pressure average. Network traffic belongs to interfaces and power
readings come from batteries that expose instantaneous power. Neither is
attributed to individual processes. GPU fields depend on driver support.

## Dependencies

Activity Monitor uses Tilanux Toolkit, the System and Resources libraries
in Tilanux Framework, ICU and GoogleTest for tests.

## Open-source references

`../../System/Library/Frameworks/SystemServices/system/NvmlReader.cpp` reads NVIDIA cards through the driver's
`libnvidia-ml.so.1` the way [Resources](https://gitlab.gnome.org/GNOME/Incubator/resources)
(GPL-3.0) does: the library opened at run time, each card found by its PCI
address, and the same NVML queries for activity, video encoder and decoder,
video memory, temperature, clocks and power. Only the behaviour was followed;
no code was taken over.

## License

BSD-3-Clause; see [LICENSE](LICENSE).
