"""Exact-phase projections preserve physical amplitude and recording-time phase."""
import unittest
import numpy as np
from dsp_lab.metrics import harmonic_components


class HarmonicComponents(unittest.TestCase):
    def test_amplitude_phase_and_region_origin(self):
        rate=48000;t=np.arange(2*rate)/rate
        x=.2*np.sin(2*np.pi*250*t+.4)+.03*np.cos(2*np.pi*500*t-.7)
        audio=np.column_stack([x,np.zeros_like(x)])
        expected=np.array([.2*np.exp(1j*(.4-np.pi/2)),.03*np.exp(-.7j)])
        for start,end in ((0,rate),(rate//4,rate+rate//4)):
            actual=harmonic_components(audio,250,rate,start_frame=start,stop_frame=end,max_harmonics=2)
            np.testing.assert_allclose(actual,expected,atol=1e-12,rtol=0)
        np.testing.assert_array_equal(harmonic_components(audio,250,rate,channel=1),0)

    def test_nyquist_is_excluded_and_inputs_remain_unchanged(self):
        audio=np.ones((100,2));before=audio.copy()
        self.assertEqual(len(harmonic_components(audio,10000,48000,max_harmonics=8)),2)
        np.testing.assert_array_equal(audio,before)

    def test_invalid_regions_and_values_fail(self):
        audio=np.zeros((100,2))
        for kwargs in ({'frequency':0},{'sample_rate':0},{'frequency':24000},
                       {'start_frame':99},{'stop_frame':101},{'channel':2},
                       {'max_harmonics':True},{'start_frame':-1}):
            options={'frequency':250,'sample_rate':48000,**kwargs}
            with self.assertRaises(ValueError):harmonic_components(audio,**options)
        audio[0,0]=np.nan
        with self.assertRaises(ValueError):harmonic_components(audio,250,48000)
