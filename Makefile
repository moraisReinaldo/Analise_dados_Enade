CC = mpicc
CFLAGS = -Wall

all: enade_processor

enade_processor: enade_processor.c
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -f enade_processor

run:
	mpirun -np 4 --oversubscribe ./enade_processor


