"""The two profiles of the harness. `full` is the plan: the rehearsal and the run for record use it and nothing else.
`limited` (environment LDC_PROFILE=limited) is for dry runs while the harness is prepared: it shortens the stress
capture of L7-2 and with it the generation and the downlink. It changes waits, timeouts and index arguments of the
stimulus only; no check function, threshold or planted fault reads it. A limited run is never a record, and the
checks of L7-2 that state 60 s (LIMITED_FAILS) fail in it by design."""
import os

NAME = os.environ.get("LDC_PROFILE", "full")
if NAME not in ("full", "limited"):
    raise RuntimeError("LDC_PROFILE must be full or limited, not " + NAME)

# Checks of L7-2 that a limited run cannot meet: their rules are the plan's and are not changed for it.
LIMITED_FAILS = ("per slot: products stored in the sequence >= rate x 60 s and <= 1.1 x rate x 60 s",
                 "video: stress_video row: every input file hash is in the ground_files row and no input is a MOV file, "
                 "inputs per slot == JPEG files received of that slot, tiles == 12 (one per slot); H.264, capture span of the images >= 60 s, "
                 "frames == span x 60 + 1, duration == frames / 60 within one frame, each slot shows >= 99 percent of its images")


def pick(full, limited):
    """The value of the plan, or the shorter one of the limited profile."""
    return limited if NAME == "limited" else full
