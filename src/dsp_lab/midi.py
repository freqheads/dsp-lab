"""MIDI event encoding with an explicit caller-supplied pitch-bend range."""
import mido

def encode_event(kind, note, value, *, bend_range_semitones):
    """Encode a standard note/controller event with an explicit bend range.

    note and note velocity use MIDI integers. Wheel/pressure/sustain values use
    0..1; bend values and bend_range_semitones use semitones. Event timestamps
    are assigned by the consumer, independently of this message encoding.
    """
    if bend_range_semitones <= 0:
        raise ValueError('Positive pitch-bend range required')
    if kind in ('note_on', 'note_off'):
        return mido.Message(kind, note=note, velocity=int(value))
    if kind in ('wheel', 'sustain'):
        return mido.Message('control_change', control=1 if kind == 'wheel' else 64,
                            value=round(value * 127))
    if kind == 'pressure':
        return mido.Message('aftertouch', value=round(value * 127))
    # MIDI pitch wheel is signed 14-bit: clamp its asymmetric [-8192, 8191] range.
    if kind == 'bend':
        return mido.Message('pitchwheel', pitch=max(-8192, min(8191, round(value * 8192 / bend_range_semitones))))
    raise ValueError(kind)
