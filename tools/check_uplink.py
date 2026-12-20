# SPDX-License-Identifier: AGPL-3.0-or-later
"""Host-only LTE uplink reference sequence checks. No ESP, USB or radio access.
Run python tools/check_uplink.py after checking out the pinned .upstream/NoModem.
"""
from pathlib import Path
import hashlib
import subprocess
import tempfile

source = Path(__file__).resolve().parents[1] / ".upstream/NoModem/components/lte_phy/zc_sequence.c"
raw = source.read_bytes()
if hashlib.sha256(raw).hexdigest() != "794c1898745e9704c546c5efdec3ae38a37cfdf9dc9013798c51d95cb3000afd":
    raise SystemExit("Expected the pinned NoModem zc_sequence.c")
# Keep all upstream function bodies and tables. Supply the small subset of
# srsRAN types and helpers used by the 1 and 2 resource block paths.
body = "\n".join(line for line in raw.decode().splitlines() if not line.startswith('#include "srsran/'))
prelude = r"""
#include <stdint.h>
#include <complex.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
typedef float complex cf_t;
#define SRSRAN_NRE 12
#define SRSRAN_ZC_SEQUENCE_NOF_GROUPS 30
#define SRSRAN_ZC_SEQUENCE_NOF_BASE 2
#define SRSRAN_SUCCESS 0
#define SRSRAN_ERROR -1
#define SRSRAN_ERROR_INVALID_INPUTS -2
#define SRSRAN_ERROR_OUT_OF_BOUNDS -3
#define ERROR(...) ((void)0)
static int srsran_prime_lower_than(int n) { abort(); }
static void srsran_vec_sc_prod_fcc(const float *x, cf_t h, cf_t *z, uint32_t n) {
    for (unsigned i=0; i<n; ++i) z[i]=x[i]*h;
}
"""
checks = r"""
int main(void) {
    int cases=0;
    const int phi[]={-1,1,3,-3,3,3,1,1,3,1,-3,3};
    for(int rb=1;rb<=2;rb++) for(int group=0;group<30;group++) {
        cf_t base[24], seq[24];
        assert(!srsran_zc_sequence_generate_lte(group,0,0,rb,base));
        for(int shift=0;shift<12;shift++) {
            double angle=2*M_PI*shift/12;
            assert(!srsran_zc_sequence_generate_lte(group,0,angle,rb,seq));
            double complex dot=0;
            for(int k=0;k<12*rb;k++) {
                if(group==0 && rb==1)
                    assert(cabs(base[k]-cexp(I*phi[k]*M_PI/4))<1e-6);
                assert(fabs(cabs(seq[k])-1)<1e-6);
                assert(cabs(seq[k]-base[k]*cexp(I*angle*k))<3e-5);
                dot+=conj(base[k])*seq[k];
            }
            if(shift) assert(cabs(dot)/(12*rb)<3e-5);
            ++cases;
        }
    }
    printf("%d reference sequences passed (host only, no RF)\n",cases);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "uplink.c"
    path.write_text(prelude + body + "\n" + checks)
    exe = path.with_suffix("")
    subprocess.run(["cc", "-std=gnu11", "-Wall", "-Werror", str(path), "-lm", "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
