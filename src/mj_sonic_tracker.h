#pragma once
#include <memory>
#include <string>
#include <vector>
struct mjModel_;
struct mjData_;
class MjSonicTracker {
public:
 virtual ~MjSonicTracker()=default;
 static std::unique_ptr<MjSonicTracker> create(mjModel_*,mjData_*,const std::string&,const std::string&,const std::vector<std::string>&,std::string&);
 virtual bool submit(int,const std::vector<float>&,const std::vector<float>&,std::string&)=0;
 virtual bool step(std::string&)=0;
 virtual void defeat(int,bool)=0;
};
