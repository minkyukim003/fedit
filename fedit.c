#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>

#include <sys/stat.h>
#include <sys/types.h>

#include <getopt.h>
#include <errno.h>
#include <fcntl.h>

#include <stdbool.h>

#include "mu.h"

#define USAGE \
    "Usage: fedit [-h] [-l NROTL] [-x NEXPAND] [-c NCONTRACT] [-v CHAR] [-s NSKIP] [-k NKEEP] FILE\n" \
    "\n" \
    "Modify the contents of FILE based on the specified operations.\n" \
    "\n" \
    "optional arguments\n" \
    "   -h, --help\n" \
    "       Show usage statement and exit.\n" \
    "\n" \
    "   -l, --rotate-left NROTL\n" \
    "       Rotate the file NROTL bytes to the left (with wrap around).\n" \
    "\n" \
    "   -x, --expand NEXPAND\n" \
    "       Expand the file by NEXPAND bytes. The value of the new bytes is given by the --value option.\n" \
    "\n" \
    "   -c, --contract NCONTRACT\n" \
    "       Contract (shrink) the file by NCONTRACT bytes. If NCONTRACT is greater than the file size, shrink the file to 0 bytes.\n" \
    "\n" \
    "   -v, --value CHAR\n" \
    "       The character value used when expanding the file. Default is 'A'.\n" \
    "\n" \
    "   -k, --keep NKEEP\n" \
    "       Keep this many bytes (starting from the offset provided by --skip) and remove all others. If the end of the file is reached, fewer than NKEEP bytes may be kept.\n" \
    "\n" \
    "   -s, --skip NSKIP\n" \
    "       Skip NSKIP bytes before keeping. This option is used with --keep and has a default value of 0. It is an error to use this option without --keep.\n"

static void usage(int status){
    puts(USAGE);
    exit(status);
}

static ssize_t
file_size(const char *path){
    int ret;
    struct stat statbuf;

    ret = stat(path, &statbuf);
    return ret == -1 ? -errno : statbuf.st_size;
}

void 
opt_dtct(char* opt){
    if(opt[0] == '-'){
        mu_die("an option has been recognized as an argument for an option.");
    }
}

void 
int_only(char* opt) {
    char* string = opt;
    //printf("The option is: %s.\n", string);
    //printf("The size of the option is: %lu.\n", strlen(string));

    int i = 0;
    while (string[i] != '\0') {
        char ptr = string[i];  // Initialize ptr here
        //printf("In string: %c\n", ptr);

        // Check if the character is not a digit
        if (!isdigit(ptr)) {
            mu_die("incorrect option argument; only takes in integer values.");
        }
        i++;
    }
}

char*
read_line(char *path){
    FILE *file;
    size_t n = 0;
    ssize_t len = 0;
    char* line = NULL; 
    char* ret_line = NULL;

    //printf("fopen path: %s.\n", path);

    file = fopen(path, "r");
    if(file == NULL){
        //printf("debug fopen.\n");
        mu_die("no such file.");
    }

    //printf("debug point 2 for fopen.\n");
    len = getline(&line, &n, file);
    //printf("%s\n", line);

    if(len < 0){
        //EOF
        //printf("read line: %s\n", line);
        if(errno != 0){
            mu_die("error reading in line.");
        }
        goto cleanup;
    }

    ret_line = mu_malloc(len + 1);
    mu_strlcpy(ret_line, line, len + 1);

    cleanup:
        free(line);
        if(file != NULL){
            fclose(file);
        }

    return ret_line;
}

int
write_line(char* path, char* input_line){
    FILE *file;
    char* fpath = path; 
    char* line = input_line;

    file = fopen(fpath, "w");
    if(file == NULL){
        return 1;
    }

    fprintf(file,"%s",line);

    fclose(file);

    return 0;
}

char*
rotate_left(int rot_val, int size, char* input_line){
    char* line = input_line;
    size_t lsize = strlen(line);
    char* ret; 
    int rot = rot_val;
    int erot = 0;
    int fsize = size; 

    if(rot < 0)
        mu_die("negative lrotl value inputted.");

    if(fsize < rot){
        erot = rot % fsize; 
    }
    else{
        erot = rot; 
    }

    ret = mu_malloc(lsize);

    strncpy(ret, line + erot, lsize - erot);
    strncpy(ret + (lsize - erot), line, erot);

    ret[lsize] = '\0';

    //printf("%s\n",ret);

    return ret; 
}

char*
expand(int expand_val, char* input_line, char* input_value){
    char* line = input_line;
    size_t lsize = strlen(line);
    int xpand_by = expand_val;
    char* ret; 
    char* value = input_value;

    ret = mu_malloc(lsize + xpand_by + 1);

    for(size_t i = 0; i < lsize; i++){
        ret[i] = line[i];
    }

    for(size_t i = lsize; i < xpand_by + lsize; i++){
        //printf("line at i: %c.\n", line[i]);
        //printf("value: %c.\n", value[0]);
        ret[i] = value[0];
    }

    ret[lsize + expand_val + 1] = '\0';

    //printf("%s\n",ret);

    return ret; 
}

char*
contract(int contract_val, char* input_line, int file_size){
    int cval = contract_val;
    //printf("%s\n", input_line);

    char* line = input_line;
    size_t len = strlen(line);
    //printf("%ld\n", len);

    char* ret; 

    if(file_size <= cval){
        ret = mu_malloc(1);
        ret[0] = '\0';
    }

    else if(file_size > cval){
        ret = mu_malloc(len - cval);

        for(size_t i = 0; i < len - cval; i++){
            ret[i] = line[i];
        }

        ret[len - cval] = '\0';
    }

    //printf("after contract line is: %s\n", ret);

    return ret;
}

char*
keep(int keep_val, int skip_val, char* input_line, int file_size){
    char* line = input_line;
    char* ret;

    int kval = keep_val;
    int sval = skip_val; 
    int fsize = file_size; 

    size_t len = strlen(line);

    int remsize = len - sval;

    if(sval >= fsize){
        ret = mu_malloc(1);
        ret[0] = '\0';
    }

    else if(sval < fsize){
        if(kval > remsize){
            kval = remsize;
        }

        ret = mu_malloc(kval + 1);

        int line_ind = sval;
        for(int i = 0; i < kval; i++){
            ret[i] = line[line_ind];
            line_ind++;
        }

        ret[kval] = '\0';
    }

    return ret; 
}

int main(int argc, char *argv[]){
    /* 
     * TODO: delete the two MU_UNUSED lines below (they are just there so that
     * this file compiles without warnings) and implement the project.  You'll
     * want to parse the command-line arguments in main and create other
     * functions as needed.
     */
    
    //NROTL, NEXPAND, NCONTRACT, CHAR, NKEEP, NSKIP are numbers. 

    int opt, nargs;
    int ret = 0;
    int numopr = 0; 

    int fsize = 0;

    int nrotl = 0, nexpand = 0, ncontract = 0, nkeep = 0, nskip = 0; 
    char *character = "A";
    char *path = NULL;

    bool l = false, x = false, c = false, k = false, s = false; 

    char* line; 

    const char *short_opts = ":hl:x:c:v:k:s:";
    struct option long_opts[] = {
        {"help", no_argument, NULL, 'h'},
        {"rotate-left", required_argument, NULL, 'l'},
        {"expand", required_argument, NULL, 'x'},
        {"contract", required_argument, NULL, 'c'},
        {"value", required_argument, NULL, 'v'},
        {"keep", required_argument, NULL, 'k'},
        {"skip", required_argument, NULL, 's'},
        {NULL, 0, NULL, 0}
    };

    while (1) {
        opt = getopt_long(argc, argv, short_opts, long_opts, NULL);

        if (opt == -1) {
            /* processed all command-line options */
            break;
        }

        switch (opt) {
            case 'h':
                numopr++;
                usage(0);
                break;
            case 'l':
                numopr++;
                l = true;
                mu_str_to_int(optarg, 10, &nrotl);
                //printf("nrotl equals %d.\n", nrotl);
                break;
            case 'x':
                numopr++;
                //printf("parsed x.\n");
                x = true;
                mu_str_to_int(optarg, 10, &nexpand);        
                break;
            case 'c':
                numopr++;
                //printf("parsed c.\n");
                c = true;
                mu_str_to_int(optarg, 10, &ncontract);
                break;
            case 'v':
                character = optarg;
                break;
            case 'k':
                //printf("parsed k.\n");
                //printf("Option k parsed with: %s\n", optarg);
                opt_dtct(optarg);
                int_only(optarg);
                numopr++;
                k = true;
                mu_str_to_int(optarg, 10, &nkeep);
                break;
            case 's':
                //printf("parsed s.\n");
                //printf("Option s parsed with: %s\n", optarg);
                s = true;
                mu_str_to_int(optarg, 10, &nskip);
                break;
            case '?':
                mu_die("unknown option '%c' (decimal: %d)", optopt, optopt);
                break;
            case ':':
                mu_die("missing option argument for option %c", optopt);
                break;
            default:
                mu_die("unexpected getopt_long return value: %c\n", (char)opt);
        }
    }

    //error to use skip without keep.
    //printf("skip and keep condition.\n"); 
    if (s && !k) {
        mu_die("the --skip option requires the --keep option.");
    }

    //expand with value and keep with skip. Other than these pairs, no multiple operations cannot exist. 
    //printf("Number of operations: %d\n", numopr);
    //printf("num_opr condition.\n");
    if(numopr >= 2){
        mu_die("more than one operations entered.");
    }

    //printf("Option index %d.\n", optind);
    //printf("Argument at option index \"%s\".\n", argv[optind]);
    //printf("positional argument condition.\n");
    nargs = argc - optind; 
    if(nargs != 1){
        mu_die("expected one positional argument.");
    }

    //printf("%s\n",argv[optind]);

    path = argv[optind];

    //printf("filesize calculation initiated.\n");
    fsize = file_size(path);
    //printf("File size: %d\n", fsize);
    if(fsize < 0)
        mu_die("no such file.");
    else if (fsize == 0){
        mu_die("file is empty.");

    }

    line = read_line(path);
    //printf("read line function initiated.\n");

   //printf("line: %s.\n", line);

    if(l == true)
        {
            line = rotate_left(nrotl, fsize, line);
            if(write_line(path, line) == 1)
                {
                    mu_die("error writing line");
                }
        }
    else if(x == true)
        {
            line = expand(nexpand, line, character);
            if(write_line(path, line) == 1)
                {
                    mu_die("error writing line");
                }
        }
    else if(c == true)
        {
            //printf("contract debug 0.\n");
            line = contract(ncontract, line, fsize);
            //printf("contract function passed.\n");
            if(write_line(path, line) == 1)
                {
                    mu_die("error writing line");
                }
        }
    else if(k == true)
        {
            if(s == true)
                line = keep(nkeep, nskip, line, fsize);
            else
                line = keep(nkeep, 0, line, fsize);

            if(write_line(path, line) == 1)
                {
                    mu_die("error writing line");
                }
        }

    if(line[0] == '\0')
        free(line);
    return ret;
}




