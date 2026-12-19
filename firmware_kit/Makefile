CC ?= gcc
CFLAGS = -std=c99 -Wall -Wextra -O2
all: test
test_zscore: nd_zscore.c test_zscore.c ; $(CC) $(CFLAGS) $^ -o $@
test_proto: nd_proto.c test_proto.c ; $(CC) $(CFLAGS) $^ -o $@
test: test_zscore test_proto
	./test_zscore wfl_test_vectors.csv
	./test_proto examples
# same tests under AddressSanitizer + UBSan (catches any out-of-bounds read); needs gcc/clang with sanitizer support
test_asan: nd_proto.c test_proto.c nd_zscore.c test_zscore.c
	$(CC) -std=c99 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra nd_proto.c test_proto.c -o test_proto_asan && ./test_proto_asan examples
	$(CC) -std=c99 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra nd_zscore.c test_zscore.c -o test_zscore_asan && ./test_zscore_asan wfl_test_vectors.csv
clean: ; rm -f test_zscore test_proto test_zscore_asan test_proto_asan test_at
# needs a running server and a device token:  make test_at HOST=127.0.0.1 PORT=8000 TOKEN=ndm_xxx DEV=ARIES01
HOST ?= 127.0.0.1
PORT ?= 8000
test_at: nd_at_esp8266.c nd_proto.c test_at_esp8266.c ; $(CC) $(CFLAGS) $^ -o $@ && ./$@ $(HOST) $(PORT) $(TOKEN) $(DEV)
