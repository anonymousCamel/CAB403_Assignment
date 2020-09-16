all: overseer controller run_overseer

overseer: overseer.c
	gcc -o overseer overseer.c -Wall && ./overseer &

controller: controller.c
	gcc -o controller controller.c -Wall
	
run_overseer: overseer
	./overseer &


