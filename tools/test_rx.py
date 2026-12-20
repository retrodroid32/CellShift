# SPDX-License-Identifier: AGPL-3.0-or-later
"""Exercise the patched scanner's REG mapping and diversity combining on a host."""
from pathlib import Path
import tempfile
import subprocess
import sys

root = Path(sys.argv[1]) / "components/lte_phy"
dl = (root / "dl_rar.c").read_text()
regs = (root / "cell_regs.c").read_text()
def section(start, end):
    i = dl.index(start)
    return dl[i:dl.index(end, i)]

code = """
#include <complex.h>
#include <stdbool.h>
#include <stdint.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#define NCRS 100
#define CELL_REGS_MAX 400
typedef float complex cplxf;
static int PCI;
static cplxf cs_h2[NCRS],cs_h3[NCRS];
""" + regs[regs.index("uint16_t cell_pdcch_regs"):] + section(
    "static cplxf crs_interp(const cplxf* h", "static void control_channel_crs_ref"
) + section("static inline void sfbc_soft(", "static inline void sfbc_pair_samples(") + section(
    "/* SFBC-FSTD alternates", "static void pdcch_reg_llr"
) + """
int main(void) {
    int runs=0;
    for(int ports=2;ports<=4;ports+=2){
        cs_select_ports(ports);
        cplxf h0[100],h1[100];
        for(int i=0;i<100;i++) {
            h0[i]=0.5f+0.6f*I; h1[i]=-0.3f+0.2f*I;
            cs_h2[i]=-0.6f-0.7f*I; cs_h3[i]=0.7f-0.3f*I;
        }
        for(PCI=0;PCI<504;PCI++)for(int res=0;res<4;res++)for(int ext=0;ext<2;ext++){
            assert(!esp_sdr_cell_regs_build(PCI,res,ext));
            int groups[]={2,4,7,13};
            for(int c=0;c<3;c++){
                int available=96+c*150-(ports==4 && c?50:0)-groups[res]*(ext?c+1:3);
                assert(cell_pdcch_nregs[c]==available/9*9);
                bool seen[1800]={0};
                for(int j=0;j<cell_pdcch_nregs[c];j++){
                    int r=cell_pdcch_regs[c][j],l=r/600,k[4];
                    assert(l<=c);
                    pdcch_reg_res(r%600,l,k);
                    for(int i=0;i<4;i++){
                        assert(k[i]>=0 && k[i]<600);
                        if(l==0 || (ports==4 && l==1)) assert(k[i]%3!=PCI%3);
                        assert(!seen[l*600+k[i]]);
                        seen[l*600+k[i]]=true;
                    }
                    if(j%37) continue;
                    cplxf rx[4];
                    for(int p=0;p<2;p++){
                        cplxf a=ports==2 || !p?h0[0]:h1[0];
                        cplxf b=ports==2?h1[0]:p?cs_h3[0]:cs_h2[0];
                        rx[2*p]=a*(1+I)-b*(-1+I);
                        rx[2*p+1]=a*(-1-I)+b*(1-I);
                    }
                    float soft[8];
                    pdcch_reg_soft(rx,k,h0,h1,soft,true);
                    for(int i=0;i<8;i++) assert(fabsf(soft[i]-(i%4<2?1:-1))<1e-4f);
                }
                runs++;
            }
        }
    }
    printf("%d mapping and combining cases passed\\n",runs);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / "test.c"
    src.write_text(code)
    exe = src.with_suffix("")
    subprocess.run(["cc","-std=gnu11","-O2","-Wall","-Werror",str(src),"-lm","-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
