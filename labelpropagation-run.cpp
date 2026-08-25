#include "pregel_app_labelpropagation.h"

int main(int argc, char* argv[]){
        init_workers();
        pregel_labelpropagation("/user/david16/lpFolder", "/user/david16/lpOutput", true);
        worker_finalize();
        return 0;
}
