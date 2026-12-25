import sys, tarfile
with tarfile.open(sys.argv[1], "r:bz2") as t:
    t.extractall(sys.argv[2], filter="fully_trusted")
