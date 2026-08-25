#include "pregel_app_trianglecount.h"

int main(int argc, char* argv[]){
        init_workers();
        pregel_trianglecount("/user/david16/triFolder", "/user/david16/triOutput", true);
        worker_finalize();
        return 0;
}
