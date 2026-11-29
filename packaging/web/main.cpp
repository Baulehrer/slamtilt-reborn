#include "assets/mean_import.h"
#include "import/import_media.h"
#include "assets/windows_table.h"
#include "physics/pirate_session.h"
#include <emscripten.h>
#include <SDL3/SDL.h>
#include <filesystem>
#include <cctype>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
namespace fs=std::filesystem;
int slam_native_view_main(int,char**);
int slam_native_slice_main(int,char**);
namespace {std::string error,root,source="windows";std::vector<std::uint8_t> preview;
const char* ids[]={"mean","pirate","space","demon"};
std::string dat_name(int id){return std::string(id==0?"MEAN":id==1?"PIRATE":id==2?"SPACE":"DEMON")+".DAT";}
}
extern "C" {
EMSCRIPTEN_KEEPALIVE const char* web_error(){return error.c_str();}
EMSCRIPTEN_KEEPALIVE void web_storage(){EM_ASM({
 try{FS.mkdir('/user');}catch(e){}
 FS.mount(IDBFS,{},'/user');
 FS.syncfs(true,function(err){window.webStorageReady(err?String(err):"");});
});}
EMSCRIPTEN_KEEPALIVE int web_restore(){try{std::ifstream f("/user/data.json");if(!f)return 0;nlohmann::json j;f>>j;root=j.at("root");source=j.at("source");return 1;}catch(...){return 0;}}
EMSCRIPTEN_KEEPALIVE int web_has_table(int id){return id>=0&&id<4&&fs::exists(fs::path(root)/ids[id]/dat_name(id));}
// Imports whatever the player selected (DATs, ADFs, CD images, archives) from
// /input. Returns 0 when at least one table was imported; the plain-language
// report is available through web_error() either way.
EMSCRIPTEN_KEEPALIVE int web_import(){try{
 error.clear();const auto destination=fs::path("/user/import-"+std::to_string(static_cast<unsigned long long>(emscripten_get_now()*1000)));
 slam::media::ImportPaths paths;paths.prefs=destination/"staging";paths.mean_recipe="/meta/mean-demo-startup.json";
 paths.mean_profile="/meta/mean-data.sha256";paths.amiga_metadata="/meta";
 for(int i=1;i<4;++i)paths.retail_recipes[std::size_t(i-1)]=fs::path("/meta")/(std::string(ids[i])+"-retail-startup.json");
 const auto report=slam::media::import_media({"/input"},paths);
 std::string imported_source;unsigned count=0;
 for(const auto&r:report.tables){
  if(r.state!=slam::media::TableState::Imported)continue;
  int i=0;while(i<4&&r.table!=ids[i])++i;
  if(i==4||fs::exists(destination/ids[i]))continue;
  fs::rename(r.data,destination/ids[i]);++count;
  if(imported_source.empty()||r.source=="amiga")imported_source=r.source;
 }
 fs::remove_all(destination/"staging");
 for(const auto&r:report.tables)if(!r.detail.empty()){error=r.detail;break;}
 if(error.empty()&&!report.problems.empty())error=report.problems.front();
 if(!count){fs::remove_all(destination);if(error.empty())error="No Slam Tilt game files were found.";return 1;}
 // Keep earlier imported tables that this selection did not contain.
 if(!root.empty())
  for(int i=0;i<4;++i)if(!fs::exists(destination/ids[i])&&fs::exists(fs::path(root)/ids[i]))fs::rename(fs::path(root)/ids[i],destination/ids[i]);
 root=destination.string();source=imported_source=="amiga"?"amiga":"windows";
 std::ofstream("/user/data.json")<<nlohmann::json{{"root",root},{"source",source}}.dump();return 0;
 }catch(const std::exception&e){error=e.what();return 1;}}
EMSCRIPTEN_KEEPALIVE const std::uint8_t* web_preview(int id){try{if(!web_has_table(id))return nullptr;preview=slam::load_windows_table(fs::path(root)/ids[id]/dat_name(id)).rgba;return preview.data();}catch(...){return nullptr;}}
EMSCRIPTEN_KEEPALIVE int web_step_probe(unsigned steps){try{
 const auto data=fs::path(root)/"pirate";
 slam::PirateSession session(data/"pirate-prepared",data/"PIRATE.DAT",slam::PirateTickMode::Full);
 session.enable_lamps(true);for(unsigned i=0;i<steps;++i)session.step();return int(session.ticks());
 }catch(const std::exception&e){error=e.what();return -1;}}
EMSCRIPTEN_KEEPALIVE int web_play(int id,unsigned steps){try{
 if(!web_has_table(id))throw std::runtime_error("Import this table first.");setenv("SLAM_ASSET_SOURCE",source.c_str(),1);setenv("SLAM_FRONTEND_SESSION","1",1);setenv("SLAM_TABLE_PROFILES","/meta/table-profiles.json",1);
 const auto data=fs::path(root)/ids[id];std::vector<std::string> args;
 if(id==1){args={"slamview",(data/dat_name(id)).string(),"--pirate-play",(data/(std::string(ids[id])+"-prepared")).string()};}
 else args={"slamslice",ids[id],(data/(std::string(ids[id])+"-prepared")).string(),(data/dat_name(id)).string(),"--presentation","--windowed"};
 if(steps && EM_ASM_INT({return !!window.rebornTest.noAudio;}))args.push_back("--no-audio");
 if(steps || EM_ASM_INT({return !!window.rebornTest.trace;}))args.insert(args.end(),{id==1?"--trace-output":"--trace","/user/web-last-play.json"});
 if(steps){args.insert(args.end(),{"--frames",std::to_string(steps/4+1)});if(id!=1)args.insert(args.end(),{"--realtime-steps",std::to_string(steps)});}
 std::vector<char*> argv;for(auto&s:args)argv.push_back(s.data());argv.push_back(nullptr);error.clear();return id==1?slam_native_view_main(int(args.size()),argv.data()):slam_native_slice_main(int(args.size()),argv.data());
 }catch(const std::exception&e){error=e.what();return 1;}}
}
int main(){setenv("SLAM_TABLE_PROFILES","/meta/table-profiles.json",1);return 0;}
