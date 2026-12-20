"""Sample-fixture MIDI encoding; bend range is explicitly +/-2 semitones."""
import mido

def midi_message(kind, note, value):
    if kind in ('note_on', 'note_off'):
        return mido.Message(kind, note=note, velocity=int(value))
    if kind in ('wheel', 'sustain'):
        return mido.Message('control_change', control=1 if kind == 'wheel' else 64,
                            value=round(value * 127))
    if kind == 'pressure':
        return mido.Message('aftertouch', value=round(value * 127))
    if kind == 'bend':
        # Every fixture assumes a +/-2 semitone bend range in both engines.
        return mido.Message('pitchwheel', pitch=max(-8192, min(8191, round(value * 8192 / 2))))
    raise ValueError(kind)
