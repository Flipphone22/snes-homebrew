cd "$(dirname "$0")/../.."; O=~/sadoom/pvs
gcc -O3 -march=native -fwrapv -fopenmp -w build/pvs/pvs.c -o $O/pvs -lm || exit 1
time OMP_NUM_THREADS=4 nice $O/pvs ../build/femto.wad $O ${1:-3000000} $O/demo1.sight $O/demo2.sight $O/demo3.sight
