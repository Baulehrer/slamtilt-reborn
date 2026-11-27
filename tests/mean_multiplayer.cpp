// Original F1..F8 multiplayer turn rotation for the native Mean simulation.
#include "core/mean_diagnostic_input.h"
#include "physics/mean_simulation.h"
#include <iostream>
#include <stdexcept>
int main(int argc,char**argv){if(argc!=4)return 2;try{
 slam::MeanSimulation s(argv[1],argv[2],argv[3]);
 auto fail=[](const std::string&m){throw std::runtime_error(m);};
 // Single player unchanged, players can join only on player1 ball1 at zero score.
 s.set_retail_minigame(true);s.start_game(1);s.set_continuous_play(true);s.set_endless_play(false);s.set_launch(true);
 if(s.player_count()!=1||!s.add_players(3)||s.player_count()!=3)fail("join on ball1 failed");
 s.start_game(2);s.set_continuous_play(true);s.set_endless_play(false);s.set_launch(true);if(s.player_count()!=2||s.current_player()!=1)fail("start_game(2)");
 slam::MeanDiagnosticInput keys(7);unsigned turns=0,last=1;std::vector<unsigned> order{1};
 for(unsigned tick=0;tick<600000&&!s.game_over();++tick){const auto k=keys.next();s.set_flippers(k[0],k[1]);
  if(s.minigame_active()&&tick%240==0)s.press_plunger();
  if(!s.step()&&!s.game_over())fail(s.status());s.take_audio_requests();
  if(s.score()&&s.add_players(4))fail("join accepted after scoring");
  if(s.current_player()!=last){last=s.current_player();order.push_back(last);++turns;}}
 if(!s.game_over())fail("two-player game did not finish");
 const auto scores=s.player_scores();
 std::cout<<"order:";for(auto p:order)std::cout<<' '<<p;std::cout<<"\nscores: "<<scores[0]<<' '<<scores[1]<<" bonuses "<<s.bonus_completions()<<'\n';
 if(scores.size()!=2||s.bonus_completions()<6)fail("expected at least 3 balls per player");
 if(order.size()<6||order[1]!=2||order[2]!=1)fail("rotation not alternating");
 s.start_game(1);if(s.player_count()!=1||s.score())fail("reset to single player");
 std::cout<<"PASS Mean multiplayer rotation\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
