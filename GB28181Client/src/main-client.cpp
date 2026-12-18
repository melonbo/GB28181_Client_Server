#include "common.h"

Config loadConf(const char * config_path){

    Config conf ;
    conf.register_protcal = 1;
    conf.server_port = 5060;
    conf.server_sip = "340200000010000000001";
    conf.server_ip = "172.16.42.1";
    conf.local_sip = "340200000020000000001";
    conf.h264_path = "";
    conf.password = "12345678";
    conf.thread_count = 2;
    return conf;

}

int main_client(int argc,char ** argv){

    Config conf;
    std::cout <<argc << std::endl;
    char config_path[128] = {0};
    if (argc < 2){
        strcpy(config_path,"./config.yml");
    }else{
        strcpy(config_path,argv[1]);
    }

    conf  = loadConf(config_path);
    std::cout << conf.server_sip << std::endl;
    
#if 1
    extern std::vector<Nalu*> nalu_vector;
    if(nalu_vector.empty()){
			if (load(conf.h264_path.c_str()) < 0) {
				std::cout << "h264 file not found" << std::endl;
				return -1;
			}
		}
    NaluProvider* provider = nullptr;
    size_t size = nalu_vector.size();
    std::vector<Nalu*>* current_nalu_vector = new std::vector<Nalu*>();
    for (int i = 0; i < size; i++) {
		Nalu * nalu = nalu_vector.at(i);

		char * copy_packet = (char *)malloc(nalu->length * sizeof(char));

		memcpy(copy_packet, nalu->packet, nalu->length);

		Nalu * copy_nalu = new Nalu();
		copy_nalu->packet = copy_packet;
		copy_nalu->length = nalu->length;
		copy_nalu->type = nalu->type;
		current_nalu_vector->push_back(copy_nalu);
	}
	provider = new NaluProvider(current_nalu_vector);
    Device * device = new Device(conf.local_sip.c_str(),conf.server_sip.c_str(),conf.server_ip.c_str(),
        conf.server_port,conf.password.c_str(),conf.register_protcal,provider);
    device->start_sip_client(3000);
    Device * device1 = new Device("32003200320000000002",conf.server_sip.c_str(),conf.server_ip.c_str(),
        conf.server_port,conf.password.c_str(),conf.register_protcal,provider);
    device1->start_sip_client(3001);
    char  char1 =  getchar();
    if (char1 == 49){
        device->stop_sip_client();
    }   

    for(;;){
        if (false){
            printf("111\n");
        }
    }
    return 0;
#endif

}
