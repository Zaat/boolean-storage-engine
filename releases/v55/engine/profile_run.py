import cProfile,pstats,sys
from qualify_global54 import bench
p=cProfile.Profile(); p.runcall(bench,*map(int,sys.argv[1:]));pstats.Stats(p).sort_stats('cumulative').print_stats(45)
