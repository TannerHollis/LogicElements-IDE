#pragma once

/** What the canvas shows: the circuit, or which signals are recorded. */
enum class OverlayMode
{
    Normal,
    SER,
    EventRecorderLevel1,
    EventRecorderLevel2,
    EventRecorderLevel3,
    EventRecorder = EventRecorderLevel1
};
