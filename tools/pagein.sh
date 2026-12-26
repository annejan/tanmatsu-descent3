#!/bin/sh
# Page-ins of the bitmap store and the lightmap store per game frame.  Usage: tools/pagein.sh <run> ...
for r; do awk -v r="$r" '/^B /{n++; s+=$6; b+=$8; if($8>mb)mb=$8; if($6>0)k++; if($8>100000)big++; lm+=$12; if($2>5&&$4>m)m=$4}
END{printf "%-14s frames %d  page-ins %.2f/frame  %.1f kB/frame  worst %.0f kB  frames with any %.0f%%  over 100 kB %.1f%%  store peak %.2f MB  lightmap page-ins %.2f/frame\n",r,n,s/n,b/n/1e3,mb/1e3,100*k/n,100*big/n,m/1e6,lm/n}' run/$r/frames.txt; done
