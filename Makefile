all: overseer controller run_overseer

overseer: overseer.c
	gcc -pthread -o overseer overseer.c -Wall

controller: controller.c
	gcc -o controller controller.c -Wall
	
run_overseer: overseer
	./overseer 12345 &

clean:
	rm overseer && rm controller

