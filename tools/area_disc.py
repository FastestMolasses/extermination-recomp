"""The disc-only fallback shared by export_area{00,02,04,06,22}_common and the
*_assets tools (docs/DISC_ONLY.md "disc-areas-a").

`disc_only(paths)`: no recorded capture of the area (or EM_DISC_ONLY=1).
`disc_capture(C, profile)`: [DiscCapture(C.AREA, C.SUB, pinned cursor of
`profile`)], checked to carry the area's overlay at the arena. Callers run
every RAM comparison over `export_area01_common.recorded(caps)`.
"""
from __future__ import annotations

import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))


def disc_only(paths) -> bool:
    return os.environ.get('EM_DISC_ONLY') == '1' or not list(paths)


def disc_capture(C, profile: str | None = None):
    import disc_capture as DC
    cap = DC.DiscCapture(C.AREA, C.SUB, DC.pinned_cursor(C.AREA, C.SUB, profile))
    if cap.ram[C.OVERLAY_ARENA:C.OVERLAY_ARENA + 4] != b'MWo3' or C.u32(cap.ram, C.OVERLAY_ARENA + 4) != C.OVERLAY_ID:
        raise SystemExit(f'the disc image has no AREA{C.AREA:02d} overlay at the arena')
    print(f'no AREA{C.AREA:02d} sub-{C.SUB} capture: using {cap.name} (the disc-built load image); RAM checks skipped')
    return [cap]
