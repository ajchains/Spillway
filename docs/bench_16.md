../../bench.sh -j=16 -r=3 sp je mi tc sn sys larson larson-sized mstress glibc-thread

../../bench.sh -j=16 -r=3 sp je mi tc sn sys redis rocksdb

../../bench.sh -j=16 -r=3 sp je mi tc sn sys sh6bench sh8bench alloc-test xmalloc-test rptest

../../bench.sh -j=16 -r=3 sp je mi tc sn sys cscratch cthrash

#------------------------------------------------------------------
# test    alloc   time  rss    user  sys  page-faults page-reclaims
larsonN     sp    2.034 124676 79.77 0.35 2 39807
larsonN     je    1.754 156732 79.89 0.28 1 51416
larsonN     mi    1.835 182880 79.71 0.55 1 212975
larsonN     tc    1.731 107976 80.26 0.23 1 27593
larsonN     sn    2.017 214776 79.98 0.25 1 54201
larsonN     sys   2.631 135768 73.14 5.33 0 35903
larsonN-sized sp    2.003 125128 79.78 0.35 1 40740
larsonN-sized je    1.694 162104 79.93 0.25 0 48837
larsonN-sized mi    1.861 183424 79.75 0.51 0 219853
larsonN-sized tc    1.739 107060 80.26 0.22 0 27546
larsonN-sized sn    2.042 217836 80.21 0.24 0 55141
larsonN-sized sys   2.642 139116 73.48 4.98 0 36699
mstressN    sp    00.68 862440 5.85 0.50 0 217296
mstressN    je    01.02 307840 4.83 4.29 0 2044558
mstressN    mi    00.68 671620 5.87 0.48 0 193901
mstressN    tc    00.72 301732 6.48 0.25 0 77821
mstressN    sn    00.82 461172 6.67 0.51 0 116995
mstressN    sys   01.03 501204 5.93 1.88 0 813620
glibc-thread sp    .624 7104 31.94 0.01 0 2086
glibc-thread je    .633 9772 31.96 0.02 0 2838
glibc-thread mi    .618 7736 31.99 0.00 0 1678
glibc-thread tc    .947 9432 31.98 0.01 0 2548
glibc-thread sn    .598 12452 31.98 0.01 0 3706
glibc-thread sys   .725 7680 31.99 0.00 0 1386
larsonN     sp    1.944 126424 79.82 0.30 0 40959
larsonN     je    1.711 160776 79.95 0.24 0 48024
larsonN     mi    1.813 183508 79.77 0.50 0 222943
larsonN     tc    1.770 106496 80.26 0.21 0 27348
larsonN     sn    1.985 215800 79.98 0.24 0 54633
larsonN     sys   2.658 134228 73.56 4.90 0 35391
larsonN-sized sp    1.976 125512 79.81 0.33 0 40454
larsonN-sized je    1.647 162224 79.95 0.23 0 48502
larsonN-sized mi    1.852 179260 79.75 0.52 0 222632
larsonN-sized tc    1.728 109128 80.27 0.22 0 27613
larsonN-sized sn    2.031 216352 79.97 0.24 0 54679
larsonN-sized sys   2.700 134352 73.70 4.85 0 35363
mstressN    sp    00.69 852708 5.91 0.52 0 214779
mstressN    je    01.01 307436 4.76 4.35 0 2046061
mstressN    mi    00.66 670744 5.84 0.47 0 197697
mstressN    tc    00.70 303968 6.43 0.26 0 78299
mstressN    sn    00.80 469620 6.63 0.48 0 118971
mstressN    sys   01.00 558764 5.97 1.74 0 730891
glibc-thread sp    .630 7840 31.94 0.02 0 2118
glibc-thread je    .619 9968 31.96 0.01 0 2844
glibc-thread mi    .605 7364 31.99 0.00 0 1697
glibc-thread tc    .948 9488 31.98 0.01 0 2593
glibc-thread sn    .597 12420 31.99 0.00 0 3709
glibc-thread sys   .719 7680 31.98 0.00 0 1385
larsonN     sp    1.949 125876 79.79 0.34 0 39377
larsonN     je    1.726 162036 79.95 0.23 0 47204
larsonN     mi    1.802 180908 79.74 0.56 0 225167
larsonN     tc    1.783 107296 80.25 0.22 0 27256
larsonN     sn    1.929 218632 79.98 0.24 0 55164
larsonN     sys   2.663 135244 73.42 5.12 0 35633
larsonN-sized sp    2.023 124324 79.82 0.31 0 39991
larsonN-sized je    1.609 166260 79.96 0.24 0 49344
larsonN-sized mi    1.812 180792 79.77 0.50 0 217386
larsonN-sized tc    1.702 109060 80.29 0.21 0 27821
larsonN-sized sn    2.002 216100 80.00 0.22 0 54402
larsonN-sized sys   2.674 134944 73.52 4.98 0 36408
mstressN    sp    00.68 851688 5.81 0.51 0 214389
mstressN    je    01.03 308056 4.80 4.31 0 2045041
mstressN    mi    00.68 669688 5.85 0.46 0 194211
mstressN    tc    00.71 298092 6.46 0.25 0 76906
mstressN    sn    00.79 454264 6.62 0.48 0 115238
mstressN    sys   00.99 513084 6.01 1.61 0 683709
glibc-thread sp    .624 7492 31.96 0.01 0 2086
glibc-thread je    .619 10244 31.98 0.00 0 2850
glibc-thread mi    .600 7404 31.99 0.00 0 1689
glibc-thread tc    .891 9232 31.99 0.00 0 2576
glibc-thread sn    .596 11908 31.98 0.01 0 3700
glibc-thread sys   .718 7352 31.98 0.00 0 1385

benchmarking on 16 cores.
use '-h' or '--help' for help on configuration options.

allocators:  sp je mi tc sn sys
tests     :  larson larson-sized mstress glibc-thread
(excluded tests:  lean lean-mathlib)

#------------------------------------------------------------------
# test    alloc   time  rss    user  sys  page-faults page-reclaims
redis       sp    3.560 9324 0.12 0.07 1 1603
redis       je    4.239 11132 0.17 0.05 0 1740
redis       mi    3.919 7976 0.14 0.07 0 1564
redis       tc    3.779 13940 0.13 0.07 0 2634
redis       sn    3.580 8988 0.12 0.08 0 1673
redis       sys   3.720 8684 0.14 0.06 0 1635
Command exited with non-zero status 127
rocksdb     sp    00.21 7748 0.00 0.04 3 493
Command exited with non-zero status 127
rocksdb     je    00.00 7496 0.00 0.00 0 495
Command exited with non-zero status 127
rocksdb     mi    00.00 7680 0.00 0.00 0 491
Command exited with non-zero status 127
rocksdb     tc    00.00 7244 0.00 0.00 0 487
Command exited with non-zero status 127
rocksdb     sn    00.00 7704 0.00 0.00 0 490
Command exited with non-zero status 127
rocksdb     sys   00.00 7464 0.00 0.00 0 491
redis       sp    3.720 9136 0.13 0.07 0 1602
redis       je    4.199 10968 0.19 0.04 0 1752
redis       mi    3.540 8516 0.12 0.06 0 1557
redis       tc    3.880 14484 0.15 0.06 0 2640
redis       sn    3.619 8668 0.12 0.07 0 1664
redis       sys   3.740 8164 0.14 0.05 0 1632
Command exited with non-zero status 127
rocksdb     sp    00.00 7712 0.00 0.00 0 489
Command exited with non-zero status 127
rocksdb     je    00.00 7724 0.00 0.00 0 495
Command exited with non-zero status 127
rocksdb     mi    00.00 6848 0.00 0.00 0 490
Command exited with non-zero status 127
rocksdb     tc    00.00 7788 0.00 0.00 0 500
Command exited with non-zero status 127
rocksdb     sn    00.00 7172 0.00 0.00 0 490
Command exited with non-zero status 127
rocksdb     sys   00.00 7468 0.00 0.00 0 488
redis       sp    3.720 9360 0.13 0.06 0 1604
redis       je    4.299 11196 0.16 0.07 0 1743
redis       mi    3.740 7924 0.13 0.07 0 1560
redis       tc    3.799 14192 0.15 0.06 0 2625
redis       sn    3.680 8652 0.12 0.07 0 1674
redis       sys   3.759 7912 0.13 0.07 0 1629
Command exited with non-zero status 127
rocksdb     sp    00.00 7452 0.00 0.00 0 493
Command exited with non-zero status 127
rocksdb     je    00.00 7728 0.00 0.00 0 493
Command exited with non-zero status 127
rocksdb     mi    00.00 7740 0.00 0.00 0 492
Command exited with non-zero status 127
rocksdb     tc    00.00 7432 0.00 0.00 0 490
Command exited with non-zero status 127
rocksdb     sn    00.00 7752 0.00 0.00 0 492
Command exited with non-zero status 127
rocksdb     sys   00.00 7440 0.00 0.00 0 484


#------------------------------------------------------------------
# test    alloc   time  rss    user  sys  page-faults page-reclaims
sh6benchN   sp    00.11 252136 1.99 0.23 0 63967
sh6benchN   je    00.14 226636 3.29 0.13 0 58505
sh6benchN   mi    00.09 221620 1.73 0.12 0 55930
sh6benchN   tc    00.13 219192 3.21 0.20 0 55246
sh6benchN   sn    00.09 265896 1.74 0.14 0 67776
sh6benchN   sys   00.41 338800 10.97 0.31 0 85869
sh8benchN   sp    00.25 124648 4.80 0.10 0 32059
sh8benchN   je    00.41 159716 9.64 0.10 0 41065
sh8benchN   mi    00.23 180148 3.89 0.14 0 46654
sh8benchN   tc    08.97 127544 150.14 92.93 0 32425
sh8benchN   sn    00.19 136564 4.07 0.13 0 35629
sh8benchN   sys   00.94 359308 22.07 0.82 0 99259
alloc-test1 sp    02.88 14604 2.87 0.00 1 3100
alloc-test1 je    02.55 12808 2.54 0.00 0 2920
alloc-test1 mi    02.49 13576 2.49 0.00 0 2958
alloc-test1 tc    02.36 16372 2.35 0.00 0 3723
alloc-test1 sn    02.63 14120 2.63 0.00 0 3106
alloc-test1 sys   03.22 14600 3.21 0.01 0 3320
alloc-testN sp    03.14 13928 47.63 0.02 0 3696
alloc-testN je    02.75 16960 43.18 0.02 0 4220
alloc-testN mi    02.77 12832 42.80 0.01 0 3427
alloc-testN tc    03.17 17396 48.01 0.04 0 4458
alloc-testN sn    02.73 16940 42.71 0.02 0 4164
alloc-testN sys   03.22 16372 50.42 0.04 0 4318
xmalloc-testN sp    0.120 16620 130.04 5.57 1 6766
xmalloc-testN je    0.145 64940 147.97 2.40 0 48782
xmalloc-testN mi    0.154 48712 157.67 0.77 0 416179
xmalloc-testN tc    49.326 42772 68.98 14.56 0 10983
xmalloc-testN sn    0.075 42120 135.20 12.64 0 11459
xmalloc-testN sys   1.225 52060 62.26 59.39 0 208179
rptestN     sp    .367 89596 1.87 0.54 1 29155
rptestN     je    .548 87096 2.46 0.74 0 35466
rptestN     mi    .549 76852 2.10 1.12 0 55324
rptestN     tc    .644 66304 2.70 0.74 0 16902
rptestN     sn    .442 74388 2.16 0.71 0 19031
rptestN     sys   1.254 49340 3.00 1.79 0 30100
sh6benchN   sp    00.11 252648 2.04 0.26 0 64066
sh6benchN   je    00.13 226328 3.45 0.13 0 58532
sh6benchN   mi    00.10 220596 1.69 0.12 0 55527
sh6benchN   tc    00.13 219192 3.24 0.18 0 55382
sh6benchN   sn    00.09 265860 1.74 0.17 0 67775
sh6benchN   sys   00.43 338032 10.91 0.26 0 85872
sh8benchN   sp    00.24 125928 4.62 0.09 0 32299
sh8benchN   je    00.37 159988 9.44 0.11 0 41149
sh8benchN   mi    00.23 181684 3.94 0.15 0 47031
sh8benchN   tc    08.82 129336 147.05 93.77 0 32742
sh8benchN   sn    00.22 136836 4.11 0.13 0 35640
sh8benchN   sys   01.02 373444 22.90 1.27 0 98935
alloc-test1 sp    02.55 14940 2.54 0.00 0 3099
alloc-test1 je    02.36 13320 2.35 0.00 0 2926
alloc-test1 mi    02.39 13336 2.38 0.00 0 2948
alloc-test1 tc    02.32 16412 2.31 0.00 0 3722
alloc-test1 sn    02.44 14080 2.43 0.00 0 3106
alloc-test1 sys   02.83 14584 2.82 0.01 0 3314
alloc-testN sp    02.99 13900 46.13 0.02 0 3698
alloc-testN je    02.70 16640 42.88 0.02 0 4218
alloc-testN mi    02.68 12848 42.58 0.01 0 3427
alloc-testN tc    03.11 16912 47.73 0.04 0 4451
alloc-testN sn    02.68 16908 42.65 0.02 0 4167
alloc-testN sys   03.17 16672 50.42 0.04 0 4315
xmalloc-testN sp    0.116 14060 131.53 5.80 0 6039
xmalloc-testN je    0.140 40180 148.52 3.05 0 24518
xmalloc-testN mi    0.154 48320 158.85 0.61 0 393066
xmalloc-testN tc    49.548 41772 69.08 14.29 0 10985
xmalloc-testN sn    0.074 16544 136.30 13.02 0 4853
xmalloc-testN sys   1.195 51400 63.77 57.85 0 275032
rptestN     sp    .363 93072 1.72 0.60 0 29437
rptestN     je    .639 89284 2.70 0.81 0 38256
rptestN     mi    .526 82520 2.12 1.06 0 51685
rptestN     tc    .637 66524 2.68 0.74 0 16915
rptestN     sn    .454 63736 2.24 0.66 0 16661
rptestN     sys   1.156 61468 2.84 1.66 0 31078
sh6benchN   sp    00.12 252392 2.06 0.24 0 64072
sh6benchN   je    00.13 227096 3.40 0.12 0 58510
sh6benchN   mi    00.09 221108 1.73 0.13 0 55727
sh6benchN   tc    00.13 219192 3.26 0.19 0 55400
sh6benchN   sn    00.09 265348 1.75 0.15 0 67772
sh6benchN   sys   00.39 338032 11.11 0.30 0 85873
sh8benchN   sp    00.23 134888 4.69 0.11 0 34576
sh8benchN   je    00.40 160048 9.59 0.10 0 41209
sh8benchN   mi    00.23 181684 3.94 0.12 0 46992
sh8benchN   tc    08.85 126184 142.38 99.12 0 32414
sh8benchN   sn    00.21 136796 4.11 0.12 0 35804
sh8benchN   sys   00.93 361292 21.99 0.55 0 105006
alloc-test1 sp    02.55 15436 2.53 0.00 0 3105
alloc-test1 je    02.36 13312 2.36 0.00 0 2925
alloc-test1 mi    02.39 13604 2.38 0.00 0 2952
alloc-test1 tc    02.32 16436 2.31 0.00 0 3722
alloc-test1 sn    02.43 14336 2.42 0.00 0 3099
alloc-test1 sys   02.89 14600 2.88 0.00 0 3317
alloc-testN sp    03.01 14928 46.34 0.02 0 3696
alloc-testN je    02.70 16892 42.95 0.01 0 4207
alloc-testN mi    02.69 13032 42.68 0.01 0 3430
alloc-testN tc    03.20 16936 47.98 0.02 0 4467
alloc-testN sn    02.72 16928 42.74 0.02 0 4162
alloc-testN sys   03.49 16648 50.77 0.03 0 4317
xmalloc-testN sp    0.117 21996 130.54 5.97 0 8247
xmalloc-testN je    0.143 78108 148.43 2.75 0 27137
xmalloc-testN mi    0.152 45432 158.90 0.65 0 391069
xmalloc-testN tc    48.831 42496 69.83 14.14 0 11062
xmalloc-testN sn    0.074 17524 136.72 13.22 0 4951
xmalloc-testN sys   1.232 51948 61.93 61.90 0 211994
rptestN     sp    .357 89508 1.87 0.45 0 28732
rptestN     je    .654 84348 2.71 0.85 0 37285
rptestN     mi    .542 78456 2.19 0.99 0 52103
rptestN     tc    .647 67608 2.90 0.52 0 17145
rptestN     sn    .456 69120 2.24 0.65 0 17894
rptestN     sys   1.245 49524 2.97 1.73 0 28855

#------------------------------------------------------------------
# test    alloc   time  rss    user  sys  page-faults page-reclaims
cache-scratch1 sp    01.31 7444 1.30 0.00 0 649
cache-scratch1 je    01.16 7800 1.16 0.00 0 673
cache-scratch1 mi    00.89 7720 0.88 0.00 0 625
cache-scratch1 tc    00.89 7992 0.89 0.00 0 1545
cache-scratch1 sn    00.90 7704 0.89 0.00 0 639
cache-scratch1 sys   01.15 7848 1.14 0.00 0 603
cache-scratchN sp    00.09 7672 1.32 0.00 0 687
cache-scratchN je    00.08 7980 1.29 0.00 0 723
cache-scratchN mi    00.08 7180 1.31 0.00 0 648
cache-scratchN tc    00.09 7992 1.32 0.00 0 1578
cache-scratchN sn    00.08 7196 1.30 0.00 0 793
cache-scratchN sys   00.09 7436 1.30 0.00 0 647
cache-thrash1 sp    00.89 7464 0.88 0.00 0 646
cache-thrash1 je    00.91 7676 0.91 0.00 0 670
cache-thrash1 mi    00.89 7460 0.89 0.00 0 618
cache-thrash1 tc    00.99 8212 0.98 0.00 0 1548
cache-thrash1 sn    00.91 7732 0.91 0.00 0 633
cache-thrash1 sys   01.31 7480 1.30 0.00 0 598
cache-thrashN sp    00.09 7632 1.34 0.00 0 685
cache-thrashN je    00.09 7728 1.29 0.00 0 720
cache-thrashN mi    00.08 7720 1.30 0.00 0 653
cache-thrashN tc    00.09 7976 1.29 0.00 0 1578
cache-thrashN sn    00.08 7896 1.28 0.00 0 666
cache-thrashN sys   00.08 7700 1.27 0.00 0 631
cache-scratch1 sp    01.00 7472 1.00 0.00 0 652
cache-scratch1 je    00.91 7456 0.90 0.00 0 669
cache-scratch1 mi    00.93 7264 0.93 0.00 0 617
cache-scratch1 tc    00.91 7944 0.90 0.00 0 1551
cache-scratch1 sn    00.89 7740 0.89 0.00 0 641
cache-scratch1 sys   00.90 7712 0.90 0.00 0 600
cache-scratchN sp    00.09 7880 1.30 0.00 0 686
cache-scratchN je    00.12 7732 1.34 0.00 0 721
cache-scratchN mi    00.09 7732 1.28 0.00 0 655
cache-scratchN tc    00.09 7988 1.28 0.00 0 1580
cache-scratchN sn    00.08 7908 1.28 0.00 0 802
cache-scratchN sys   00.08 7480 1.27 0.00 0 645
cache-thrash1 sp    00.91 7604 0.90 0.00 0 650
cache-thrash1 je    00.90 7444 0.89 0.00 0 670
cache-thrash1 mi    00.91 7444 0.91 0.00 0 619
cache-thrash1 tc    00.94 7992 0.94 0.00 0 1545
cache-thrash1 sn    00.91 7424 0.91 0.00 0 630
cache-thrash1 sys   00.92 7412 0.91 0.00 0 601
cache-thrashN sp    00.08 7900 1.29 0.00 0 689
cache-thrashN je    00.08 7396 1.28 0.00 0 716
cache-thrashN mi    00.08 7728 1.27 0.00 0 651
cache-thrashN tc    00.11 7992 1.33 0.00 0 1576
cache-thrashN sn    00.08 7744 1.26 0.00 0 665
cache-thrashN sys   00.08 7888 1.26 0.00 0 631
cache-scratch1 sp    00.90 7584 0.89 0.00 0 649
cache-scratch1 je    00.89 7504 0.89 0.00 0 674
cache-scratch1 mi    00.89 7856 0.89 0.00 0 625
cache-scratch1 tc    00.91 7992 0.91 0.00 0 1544
cache-scratch1 sn    00.89 7880 0.89 0.00 0 637
cache-scratch1 sys   00.92 7488 0.92 0.00 0 599
cache-scratchN sp    00.09 7444 1.27 0.00 0 682
cache-scratchN je    00.08 7884 1.26 0.00 0 720
cache-scratchN mi    00.08 7648 1.26 0.00 0 655
cache-scratchN tc    00.09 7992 1.25 0.00 0 1578
cache-scratchN sn    00.08 7596 1.25 0.00 0 797
cache-scratchN sys   00.08 7688 1.25 0.00 0 646
cache-thrash1 sp    00.89 7656 0.88 0.00 0 651
cache-thrash1 je    00.92 7720 0.91 0.00 0 670
cache-thrash1 mi    00.91 7372 0.91 0.00 0 618
cache-thrash1 tc    00.91 7992 0.90 0.00 0 1545
cache-thrash1 sn    00.90 7288 0.89 0.00 0 627
cache-thrash1 sys   00.90 7664 0.90 0.00 0 601
cache-thrashN sp    00.08 7656 1.27 0.00 0 681
cache-thrashN je    00.08 7812 1.28 0.00 0 717
cache-thrashN mi    00.08 7480 1.27 0.00 0 655
cache-thrashN tc    00.09 7992 1.27 0.00 0 1580
cache-thrashN sn    00.08 7452 1.27 0.00 0 663
cache-thrashN sys   00.08 7880 1.25 0.00 0 632

