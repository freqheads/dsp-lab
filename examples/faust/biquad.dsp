// A normalized second-order transfer function; topology is generator-owned.
import("stdfaust.lib");
b0 = hslider("b0", 0.2, -2, 2, 0.001);
b1 = hslider("b1", 0.1, -2, 2, 0.001);
b2 = hslider("b2", 0.05, -2, 2, 0.001);
a1 = hslider("a1", -0.5, -2, 2, 0.001);
a2 = hslider("a2", 0.1, -2, 2, 0.001);
process = fi.tf2(b0,b1,b2,a1,a2);
