# GameHub / AppOpt parity

Scope: replace the old Wine guard for the tablet's GameHub owner, not the
entire AppOpt module. Keep the actual cgroup eligibility and the existing
affinity leases authoritative. The userspace guard is a parity oracle, not a
second controller. Do not copy device-specific configs into this repository.

| Behavior in the original guard | Port status |
| --- | --- |
| Parse NUL-delimited argv, classify Wine / preloader / nested linker / translator, preserve path spaces and reject unknown loader options | Loader parsing wired into the kernel affinity source. Retain the verified foreground owner and private-path checks; match a payload, never a global linker. |
| Select the confirmed game over Wine helpers; highest CPU time within the same class; two-window hysteresis for game-to-game handoff | Fixed-point selection and handoff primitives tested. Runtime candidate registry, auxiliary classification and sampling connections are pending. |
| Distinguish named games, generic ranked games, helpers, and special per-container cases | Original policy and test vectors recorded. Native runtime integration pending. |
| Warmup, usage smoothing, explicit masks before ranking, shared prime-core quota, tier hysteresis, named DXVK / audio exceptions | Pure tier and quota logic tested. Active kernel runtime must supply current and previous samples from the same task lifetime and call the matcher before allocating slots. |
| Resolve custom game's thread-name/rank rules, helper name-top rules and the one-thread unmatched positive-delta fallback | Not equivalent to broad 0–7 allow rules. Config bridge and runtime selection pending. |
| Restore only the masks owned by this controller on game switch, task exit, owner change or rule replacement | Use the existing kernel affinity lease, not a new writer and not an unscoped cpuset move. Native ranking lease lifecycle is not yet wired. |

The tested tablet configuration overlay currently opens named GameHub Wine
payloads to CPU 0–7 and leaves named exceptions higher priority. This is a
separate reversible workaround, not a claim of AppOpt parity.

Runtime acceptance: confirm argv payload and Android owner; compare actual
thread masks before/after warmup, after ranking and after game exit; exercise
launchers, same-name TID reuse, cross-application isolation, old AppOpt disabled;
check rank and cpuset clipping separately with a real container game. Do not
count parsing, calibration or a CI build as a successful runtime handoff.
