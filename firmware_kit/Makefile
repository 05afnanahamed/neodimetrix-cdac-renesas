CC ?= gcc
CFLAGS = -std=c99 -Wall -Wextra -O2
all: test
test_zscore: nd_zscore.c test_zscore.c ; $(CC) $(CFLAGS) $^ -o $@
test_proto: nd_proto.c test_proto.c ; $(CC) $(CFLAGS) $^ -o $@
test: test_zscore test_proto
	./test_zscore wfl_test_vectors.csv
	./test_proto examples
clean: ; rm -f test_zscore test_proto
