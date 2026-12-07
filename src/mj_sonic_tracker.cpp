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
 bool parity=std::getenv("ARDY_TRACKER_PARITY")!=nullptr;
 int parity_checks=0;
 void observe_batch(){
  std::vector<int> live;
  std::vector<float> enc,dec,tokens,actions;
  for(size_t id=0;id<actors.size();++id)if(!references[id].defeated)live.push_back(int(id));
  if(live.empty())return;
  enc.resize(live.size()*1762);dec.resize(live.size()*994);tokens.resize(live.size()*64);actions.resize(live.size()*29);
  // Keep the pinned sensor/history/sample ordering; batch only the neural MLP calls.
  for(size_t item=0;item<live.size();++item){
   int id=live[item];auto&a=*actors[id];auto&r=references[id];
   auto previous_history=a.history;
   a.observe(r.roots.data(),r.rotations.data(),uint32_t(r.roots.size()/3),d->time-r.begun,false);
   auto*e=enc.data()+item*1762;auto*v=dec.data()+item*994;
   double base[4],inverse[4],align[4]{std::cos(a.heading/2),0,0,std::sin(a.heading/2)};
   for(int k=0;k<4;++k)base[k]=float(d->qpos[a.root_q+3+k]);mju_negQuat(inverse,base);
   for(size_t f=0;f<10;++f){
    double time=d->time-r.begun+double(f)*.1;
    auto p=a.sample(r.roots.data(),r.rotations.data(),uint32_t(r.roots.size()/3),time);
    auto next=a.sample(r.roots.data(),r.rotations.data(),uint32_t(r.roots.size()/3),time+.02);
    for(size_t i=0;i<29;++i){size_t j=size_t(to_isaac[i]);e[4+f*29+i]=float(p[7+j]);e[294+f*29+i]=float((next[7+j]-p[7+j])*50);}
    double q[4],relative[4],mat[9];mju_mulQuat(q,align,p.data()+3);mju_mulQuat(relative,inverse,q);mju_quat2Mat(mat,relative);
    for(size_t row=0;row<3;++row)for(size_t col=0;col<2;++col)e[601+f*6+row*2+col]=float(mat[row*3+col]);
    const auto&h=a.history[f];std::copy(h.angular.begin(),h.angular.end(),v+64+f*3);
    std::copy(h.q.begin(),h.q.end(),v+94+f*29);std::copy(h.dq.begin(),h.dq.end(),v+384+f*29);
    std::copy(h.action.begin(),h.action.end(),v+674+f*29);std::copy(h.gravity.begin(),h.gravity.end(),v+964+f*3);
   }
   // Optional independent comparison with the original complete observation builder.
   if(parity&&parity_checks<8){
    a.history=previous_history;
    a.observe(r.roots.data(),r.rotations.data(),uint32_t(r.roots.size()/3),d->time-r.begun);
    for(size_t i=0;i<1762;++i)if(std::abs(e[i]-a.trace[0][i])>1e-6)throw std::runtime_error("Batched SONIC encoder observation parity failure");
    for(size_t i=64;i<994;++i)if(std::abs(v[i]-a.trace[1][i])>1e-6)throw std::runtime_error("Batched SONIC decoder observation parity failure");
   }
  }
  char error[1024]{};uint32_t count=uint32_t(live.size());
  if(mb_sonic_encode_batch(policy,enc.data(),enc.size(),tokens.data(),tokens.size(),count,error,sizeof(error)))throw std::runtime_error(error);
  for(size_t i=0;i<live.size();++i)std::copy_n(tokens.data()+i*64,64,dec.data()+i*994);
  if(mb_sonic_decode_batch(policy,dec.data(),dec.size(),actions.data(),actions.size(),count,error,sizeof(error)))throw std::runtime_error(error);
  for(size_t item=0;item<live.size();++item){
   auto&a=*actors[live[item]];
   if(parity&&parity_checks<8)for(size_t i=0;i<29;++i)if(std::abs(a.last_action[i]-actions[item*29+i])>1e-4)throw std::runtime_error("Batched SONIC action parity failure");
   std::copy_n(actions.data()+item*29,29,a.last_action.data());
   for(size_t i=0;i<29;++i){size_t j=size_t(to_isaac[i]);a.target[j]=float(a.joints[j].values[12]+a.joints[j].values[13]*a.last_action[i]);}
  }
  if(parity&&++parity_checks==8)std::fprintf(stdout,"SONIC BATCH OBSERVATION AND ACTION PARITY PASS actors=%u\n",count);
 }
public:
 SharedSonicTracker(mjModel *model,mjData *data):m(model),d(data){}
 ~SharedSonicTracker() override {actors.clear();if(policy)mb_sonic_free(policy);}
 bool initialize(const std::string &weights,const std::string &config,const std::vector<std::string>&prefixes,std::string &failure){
  char error[1024]{};
  if(prefixes.empty()||prefixes.size()>16){failure="SONIC roster must contain 1..16 actors";return false;}
  mb_runtime_options *options=nullptr;
  if(mb_runtime_options_create(&options,error,sizeof(error)) || mb_runtime_options_set_device(options,MB_DEVICE_CPU,error,sizeof(error)) || mb_runtime_options_set_threads(options,4,error,sizeof(error))){if(options)mb_runtime_options_free(options);failure=error;return false;}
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
    for(auto &h:a->history)h.gravity={0,0,1};a->started=false;
    actors.push_back(std::move(a));
   }
  }catch(const std::exception&e){failure=e.what();return false;}
  references.resize(actors.size());return true;
 }
 bool submit(int id,const std::vector<float>&roots,const std::vector<float>&rotations,std::string &failure)override{
  if(id<0||id>=int(actors.size())||roots.size()<6||roots.size()%3||rotations.size()!=roots.size()/3*136||roots.size()/3>1800||!valid_pose(roots.data(),roots.size(),rotations.data(),rotations.size())){failure="Invalid G1 tracker reference";return false;}
  auto &r=references[id];auto&a=*actors[id];
  if(!a.started){
   if(d->time!=0){failure="Tracker initialization is only allowed before simulation starts";return false;}
   // Match mb_physics_start: initialize once in the first reference pose.
   // No pose writes occur during subsequent physical execution or clip changes.
   const auto initial=a.convert(roots.data(),rotations.data());
   a.set_pose(d,initial);mj_forward(m,d);a.started=true;
  }
  r.roots=roots;r.rotations=rotations;r.begun=d->time;return true;
 }
 bool step(std::string &failure)override{
  try{
   for(const auto&r:references)if(r.roots.empty()){failure="Waiting for all G1 references";return false;}
   if(next_observation<0||d->time+1e-8>=next_observation){
    observe_batch();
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
