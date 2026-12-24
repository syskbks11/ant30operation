#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "penguin_signalG.h"

int	main(int argc, char *argv[]) {
	const char* name = strrchr(argv[0], '/');
	name = name ? name + 1 : argv[0];
	const bool interactive = argc == 1 ? strcmp(name, "signalGTest") == 0 :
	                         argc == 2 && strcmp(argv[1], "--interactive") == 0;
	const bool readOnce = (argc == 1 && !interactive) ||
	                     (argc == 2 && strcmp(argv[1], "--read-once") == 0);
	if(argc == 2 && strcmp(argv[1], "--help") == 0){
		puts("Usage: test_signalgen [--read-once | --interactive]\n"
		     "By default, query the SMB100A identification without changing its settings.");
		return 0;
	}
	if(!readOnce && !interactive){
		fprintf(stderr, "Usage: test_signalgen [--read-once | --interactive]\n");
		return 2;
	}

	if(penguin_signalG_init()){
		printf("penguin_signalG_init() error.");
		exit(1);
	}
	if(readOnce){
		const long size = penguin_signalG_send_and_receive("*IDN?");
		if(size > 0){
			printf("%.*s\n", static_cast<int>(size), penguin_signalG_getMassage());
		}else{
			fprintf(stderr, "The SMB100A did not return its identification.\n");
		}
		const int closeStatus = penguin_signalG_end();
		return size > 0 && closeStatus == 0 ? 0 : 1;
	}


	char cmd[256];
	long bytes_returned;

	while(1){
		printf("Input command or query ('q' to exit): ");
		if(!fgets(cmd, sizeof(cmd), stdin)){
			break;
		}
		cmd[strcspn(cmd, "\r\n")] = '\0';
		if (strncasecmp(cmd, "q",1) == 0) break;

		if (penguin_signalG_send_command(cmd) < 0){
			printf("penguin_signalG_send_command() error.");
			break;
		}
		if (strstr(cmd, "?") != 0) {
			bytes_returned = penguin_signalG_receive();
			if (bytes_returned > 0) {
				printf("%s\n", penguin_signalG_getMassage());
			}
			else if (bytes_returned == 0) {
				printf("*** [ NOTHING RECEIVED ] ***\n");
			}
			else{
				break;
			}
		}
	}
	penguin_signalG_end();
}
