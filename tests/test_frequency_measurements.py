"""Synthetic qualification of bounded frequency measurements, not synth parity."""
import unittest

import numpy as np

from dsp_lab.metrics import harmonic_profile, spectral_peak, spectral_peak_track


class FrequencyMeasurements(unittest.TestCase):
    def test_harmonic_shape_phase_cancels_origin_but_retains_shape_changes(self):
        time=np.arange(48000)/48000
        def wave(origin,second=0.37):
            theta=2*np.pi*440.37*time+origin
            mono=.25*np.cos(theta)+.1*np.cos(2*theta+second)
            return np.column_stack((mono,mono))
        first=harmonic_profile(wave(0),440.37,48000,max_harmonics=3)
        shifted=harmonic_profile(wave(1.2),440.37,48000,max_harmonics=3)
        changed=harmonic_profile(wave(1.2,second=.81),440.37,48000,max_harmonics=3)
        self.assertAlmostEqual(first[1]['shape_phase_radians'],.37,delta=1e-6)
        self.assertAlmostEqual(first[1]['shape_phase_radians'],shifted[1]['shape_phase_radians'],delta=1e-6)
        self.assertAlmostEqual(changed[1]['shape_phase_radians'],.81,delta=1e-6)
        self.assertAlmostEqual(first[1]['level_relative_fundamental_db'],20*np.log10(.4),delta=1e-6)
        self.assertIsNone(first[2]['shape_phase_radians'])
        self.assertIsNone(harmonic_profile(np.zeros((48000,2)),440,48000)[0]['phase_radians'])

    def tone(self, frequency, phase=0, seconds=1, level=0.25):
        time = np.arange(round(seconds * 48000)) / 48000
        mono = level * np.sin(2 * np.pi * frequency * time + phase)
        return np.column_stack((mono, mono))

    def test_phase_independent_frequency_and_amplitude(self):
        for phase in (0, 0.3, 2.1, 5.7):
            row = spectral_peak(self.tone(440.37, phase), 48000, 420, 460)
            self.assertAlmostEqual(row['frequency_hz'], 440.37, delta=0.0001)
            self.assertAlmostEqual(row['amplitude_dbfs'], 20*np.log10(0.25), delta=0.0002)
            self.assertFalse(row['edge_peak'])

    def test_search_band_disambiguates_louder_harmonic_and_channel(self):
        audio = self.tone(440.37) + self.tone(880.74, level=0.75)
        self.assertAlmostEqual(spectral_peak(audio,48000,420,460)['frequency_hz'],440.37,delta=0.001)
        self.assertAlmostEqual(spectral_peak(audio,48000,400,1000)['frequency_hz'],880.74,delta=0.001)
        audio[:,1] = self.tone(670.23)[:,0]
        self.assertAlmostEqual(spectral_peak(audio,48000,650,700,channel=1)['frequency_hz'],670.23,delta=0.001)

    def test_constant_and_silence_are_undefined_not_zero_hz(self):
        for value in (0, 0.25):
            row = spectral_peak(np.full((4096,2),value),48000,100,1000)
            self.assertIsNone(row['frequency_hz'])
            self.assertIsNone(row['amplitude_dbfs'])

    def test_boundary_peak_requires_review(self):
        self.assertTrue(spectral_peak(self.tone(450),48000,450,460)['edge_peak'])

    def test_tracks_frequency_change_without_fitting_or_mutating(self):
        audio=np.concatenate((self.tone(440.37),self.tone(441.19)))
        original=audio.copy()
        rows=spectral_peak_track(audio,48000,420,460,window_frames=48000,hop_frames=48000)
        self.assertEqual([r['start_frame'] for r in rows],[0,48000])
        self.assertAlmostEqual(rows[0]['frequency_hz'],440.37,delta=0.0001)
        self.assertAlmostEqual(rows[1]['frequency_hz'],441.19,delta=0.0001)
        self.assertTrue(np.array_equal(original,audio))

    def test_invalid_inputs_fail_and_tail_is_explicitly_excluded(self):
        audio=self.tone(440)
        for kwargs in ({'channel':2},{'oversampling':0},{'oversampling':1.5},{'amplitude_floor':0}):
            with self.subTest(kwargs=kwargs),self.assertRaises(ValueError):
                spectral_peak(audio,48000,420,460,**kwargs)
        for low,high in ((0,460),(460,420),(420,24000),(float('nan'),460)):
            with self.assertRaises(ValueError):spectral_peak(audio,48000,low,high)
        for invalid in (audio[:15],audio[:,0],audio*np.nan):
            with self.assertRaises(ValueError):spectral_peak(invalid,48000,420,460)
        with self.assertRaises(ValueError):spectral_peak(audio[:16],48000,440,440.01,oversampling=1)
        rows=spectral_peak_track(audio[:33000],48000,420,460,window_frames=16000,hop_frames=16000)
        self.assertEqual(len(rows),2)


if __name__ == '__main__':
    unittest.main()
