#include "mj_sonic_tracker.h"
#ifdef GMJ_WITH_SONIC
// Compile the pinned controller observation/servo implementation in this TU.
// No animation-warp or separate-world stepping entry point is used below.
#include <sonic_physics.cpp>
class SharedSonicTracker final: public MjSonicTracker {
 mb_sonic *policy=nullptr;
 mjModel *m;
 mjData *d;
 std::vector<std::unique_ptr<mb_physics>> actors;
 struct Reference {std::vector<float> roots,rotations;double begun=0;bool defeated=false;};
 std::vector<Reference> references;
 double next_observation=-1;
public:
 SharedSonicTracker(mjModel *model,mjData *data):m(model),d(data){}
 ~SharedSonicTracker() override {actors.clear();if(policy)mb_sonic_free(policy);}
 bool initialize(const std::string &weights,const std::string &config,const std::vector<std::string>&prefixes,std::string &failure){
  char error[1024]{};
  if(prefixes.empty()||prefixes.size()>16){failure="SONIC roster must contain 1..16 actors";return false;}
  mb_runtime_options *options=nullptr;
  if(mb_runtime_options_create(&options,error,sizeof(error)) || mb_runtime_options_set_device(options,MB_DEVICE_CPU,error,sizeof(error)) || mb_runtime_options_set_threads(options,1,error,sizeof(error))){if(options)mb_runtime_options_free(options);failure=error;return false;}
  auto status=mb_sonic_load(weights.c_str(),options,&policy,error,sizeof(error));mb_runtime_options_free(options);
  if(status){failure=error;return false;}
  std::ifstream f(config,std::ios::binary);char magic[8];
  f.read(magic,8);
  if(!f||std::memcmp(magic,"MBSPHY01",8)){failure="Invalid SONIC motor configuration";return false;}
  std::array<Joint,29> calibration;
  std::array<bool,34> used{};
  for(auto &j:calibration){f.read(reinterpret_cast<char*>(&j.native),4);f.read(reinterpret_cast<char*>(j.values.data()),17*sizeof(double));
   if(!f||j.native==0||j.native>=34||used[j.native]||!std::all_of(j.values.begin(),j.values.end(),[](double x){return std::isfinite(x);})||j.values[13]<=0||j.values[14]<=0||j.values[16]<=0){failure="Invalid SONIC joint calibration";return false;}used[j.native]=true;
  }
  if(!f){failure="Truncated SONIC motor configuration";return false;}
  auto lookup=[&](int type,const std::string&name){int id=mj_name2id(m,type,name.c_str());if(id<0)throw std::runtime_error("Missing tracker binding: "+name);return id;};
  try{
   for(const auto &prefix:prefixes){
    auto a=std::make_unique<mb_physics>();a->sonic=policy;a->joints=calibration;
    a->model=std::shared_ptr<mjModel>(m,[](mjModel*){});a->data=std::shared_ptr<mjData>(d,[](mjData*){});
    int root=lookup(mjOBJ_JOINT,prefix+"floating_base_joint");a->root_q=m->jnt_qposadr[root];a->root_v=m->jnt_dofadr[root];
    for(size_t j=0;j<29;++j){auto &joint=a->joints[j];int id=lookup(mjOBJ_JOINT,prefix+names[j]);joint.q=m->jnt_qposadr[id];joint.v=m->jnt_dofadr[id];joint.body=m->jnt_bodyid[id];joint.actuator=-1;
     for(int motor=0;motor<m->nactuator;++motor)if(m->actuator_trntype[motor]==mjTRN_JOINT&&m->actuator_trnid[motor*2]==id)joint.actuator=motor;
     if(joint.actuator<0||m->actuator_ctrlnum[joint.actuator]!=1)throw std::runtime_error("Tracker needs scalar torque motors");
     joint.control=m->actuator_ctrladr[joint.actuator];
    }
    a->bodies[0]=lookup(mjOBJ_BODY,prefix+"pelvis");for(size_t j=0;j<29;++j)a->bodies[j+1]=a->joints[to_isaac[j]].body;
    for(auto &h:a->history)h.gravity={0,0,1};a->started=true;
    actors.push_back(std::move(a));
   }
  }catch(const std::exception&e){failure=e.what();return false;}
  references.resize(actors.size());return true;
 }
 bool submit(int id,const std::vector<float>&roots,const std::vector<float>&rotations,std::string &failure)override{
  if(id<0||id>=int(actors.size())||roots.size()<6||roots.size()%3||rotations.size()!=roots.size()/3*136||roots.size()/3>1800||!valid_pose(roots.data(),roots.size(),rotations.data(),rotations.size())){failure="Invalid G1 tracker reference";return false;}
  auto &r=references[id];r.roots=roots;r.rotations=rotations;r.begun=d->time;return true;
 }
 bool step(std::string &failure)override{
  try{
   for(const auto&r:references)if(r.roots.empty()){failure="Waiting for all G1 references";return false;}
   if(next_observation<0||d->time+1e-8>=next_observation){
    for(size_t id=0;id<actors.size();++id){auto&r=references[id];if(!r.defeated)actors[id]->observe(r.roots.data(),r.rotations.data(),uint32_t(r.roots.size()/3),d->time-r.begun);}
    next_observation=d->time+.02;
   }
   for(size_t id=0;id<actors.size();++id){auto&a=*actors[id];if(references[id].defeated){for(const auto&j:a.joints)d->ctrl[j.control]=0;}else a.apply();}
   return true;
  }catch(const std::exception&e){failure=e.what();return false;}
 }
 void defeat(int id,bool value)override{if(id>=0&&id<int(references.size()))references[id].defeated=value;}
};
std::unique_ptr<MjSonicTracker> MjSonicTracker::create(mjModel_*m,mjData_*d,const std::string&weights,const std::string&config,const std::vector<std::string>&prefixes,std::string&error){
 auto tracker=std::make_unique<SharedSonicTracker>(m,d);if(!tracker->initialize(weights,config,prefixes,error))return {};return tracker;
}
#else
std::unique_ptr<MjSonicTracker> MjSonicTracker::create(mjModel_*,mjData_*,const std::string&,const std::string&,const std::vector<std::string>&,std::string&error){error="This MjWorld build has no SONIC tracker";return {};}
#endif
