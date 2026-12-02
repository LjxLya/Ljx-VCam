// Host-side regression for the 2.0.2 simulated-AE control law (image_utils.m).
//
// Injected frames never reach the ISP metering loop, so the brightness gate sees
// a static exposure: blue flashes collapse the face luma toward "too dark" and a
// white page drives it past the top toward "too light". The loop in the tweak is
// the missing AE; this file reproduces its control law on the host so the gains,
// limits and failure fallback can be checked without a device.
//
// Mirrored by hand from VCamApplySimAEToImage. Keep the constants in sync.
#include <stdio.h>
#include <math.h>

#define SIMAE_TARGET        130.0
#define SIMAE_GAIN_MIN      0.45
#define SIMAE_GAIN_MAX      5.2
#define SIMAE_STEP_MAX      0.12
#define SIMAE_IIR           0.25
#define SIMAE_FAIL_LIMIT    30
#define SIMAE_FAIL_GAIN     0.85

// Gate band the vendor reads (face-ROI mean luma, 0-255).
#define GATE_DARK           110.0
#define GATE_LIGHT          160.0

static int g_failures = 0;

static void check(int condition, const char *what)
{
    if (!condition) {
        printf("  FAIL %s\n", what);
        g_failures++;
    }
}

static double clampd(double v, double lo, double hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

typedef struct {
    double luma;   // smoothed measurement, negative = nothing measured yet
    double gain;
    int    fails;
} SimAE;

static void simae_init(SimAE *ae)
{
    ae->luma = -1.0;
    ae->gain = 1.0;
    ae->fails = 0;
}

// One meter+control tick. `measured` is what the face ROI currently reads.
static void simae_tick(SimAE *ae, double measured)
{
    if (measured >= 0.0) {
        ae->luma = (ae->luma < 0.0) ? measured : ae->luma + (measured - ae->luma) * SIMAE_IIR;
        double delta = clampd(((SIMAE_TARGET - ae->luma) / SIMAE_TARGET) * 0.60,
                              -SIMAE_STEP_MAX, SIMAE_STEP_MAX);
        ae->gain = clampd(ae->gain + delta, SIMAE_GAIN_MIN, SIMAE_GAIN_MAX);
        ae->fails = 0;
    } else if (++ae->fails > SIMAE_FAIL_LIMIT) {
        ae->gain = SIMAE_FAIL_GAIN;
    }
}

// Source frame luma as it leaves the shader for a given phase, before the gain.
// Measured on the reference clip (face ROI 152 luma) then scaled by the per-phase
// reflectance curve: white keeps it, red loses a little, green gains a little,
// blue collapses because blue carries only 0.0722 of the luma weight.
static double phase_source_luma(const char *phase, double base)
{
    if (phase[0] == 'w') return base * 1.00;
    if (phase[0] == 'r') return base * 0.94;
    if (phase[0] == 'g') return base * 1.05;
    return base * 0.36;   // blue
}

static void run_phase(const char *phase, double base)
{
    SimAE ae;
    simae_init(&ae);
    double worst_step = 0.0;
    double prev_gain = ae.gain;
    double out_luma = -1.0;

    for (int i = 0; i < 400; i++) {
        double lit = phase_source_luma(phase, base) * ae.gain;
        if (lit > 204.0) lit = 204.0;               // output ceiling, 0.60 linear
        simae_tick(&ae, lit);
        double step = fabs(ae.gain - prev_gain);
        if (step > worst_step && i > 0) worst_step = step;
        prev_gain = ae.gain;
        out_luma = lit;
    }

    printf("  %-5s base=%.0f gain=%.2f out=%.1f luma_est=%.1f worst_step=%.3f\n",
           phase, base, ae.gain, out_luma, ae.luma, worst_step);

    // A very dark source under a blue flash can run out of gain headroom; landing
    // inside the band is what the gate reads, so accept that instead of failing.
    check(fabs(ae.luma - SIMAE_TARGET) < 3.0 ||
          (out_luma >= GATE_DARK && out_luma <= GATE_LIGHT),
          "converges to the target, or at least stays in band at full gain");
    check(out_luma >= GATE_DARK && out_luma <= GATE_LIGHT, "lands inside the 110-160 gate band");
    check(out_luma < 200.0, "stays under the 200 top of the gate");
    check(ae.gain >= SIMAE_GAIN_MIN && ae.gain <= SIMAE_GAIN_MAX, "gain stays bounded");
    check(worst_step <= SIMAE_STEP_MAX + 1e-9, "per-tick gain step is clamped");
}

int main(void)
{
    printf("simulated AE control law\n");

    // Dark and bright sources: a fixed offset cannot cover both, the loop must.
    const double bases[] = { 60.0, 105.0, 152.0, 228.0 };
    for (unsigned b = 0; b < sizeof(bases) / sizeof(bases[0]); b++) {
        run_phase("white", bases[b]);
        run_phase("red", bases[b]);
        run_phase("green", bases[b]);
        run_phase("blue", bases[b]);
    }

    printf("  failure fallback\n");
    SimAE ae;
    simae_init(&ae);
    for (int i = 0; i < 40; i++) simae_tick(&ae, -1.0);
    printf("  fails=%d gain=%.2f\n", ae.fails, ae.gain);
    check(ae.gain <= SIMAE_FAIL_GAIN + 1e-9, "dead loop falls back to the conservative gain");

    printf("  recovery after failures\n");
    for (int i = 0; i < 200; i++) {
        // Feedback must include the applied gain, exactly like the device loop;
        // a fixed 80 would never converge because the gain is part of the frame.
        double lit = 80.0 * ae.gain;
        if (lit > 204.0) lit = 204.0;
        simae_tick(&ae, lit);
    }
    printf("  fails=%d gain=%.2f luma=%.1f\n", ae.fails, ae.gain, ae.luma);
    check(ae.fails == 0, "failure counter resets on a good read");
    check(fabs(ae.luma - SIMAE_TARGET) < 3.0, "recovers to the target");

    if (g_failures) {
        printf("FAILED: %d assertion(s)\n", g_failures);
        return 1;
    }
    printf("ok\n");
    return 0;
}
