#include <cstdio>
#include "game/BoundedTree.h"
using namespace obvr::game;
namespace {
int failures=0;
void Check(bool ok,const char* text) { if(!ok) { ++failures; std::printf("FAIL %s\n",text); } }
struct Node { bool valid=true; Node* children[3]{}; unsigned count=0; };
auto valid=[](Node* n){return n && n->valid;};
auto children=[](Node* n){return TreeChildren<Node*>{n->children,n->count};};
bool Find(Node* root,Node* target,TreeWalkBudget& budget) {
 return WalkBoundedTree(root,budget,valid,children,[&](Node* n,unsigned){return n==target;});
}
}
int main() {
 Node chain[40]; for(unsigned i=0;i<39;++i) {chain[i].children[0]=chain+i+1;chain[i].count=1;}
 TreeWalkBudget shallow{512,6}; Check(!Find(chain,chain+10,shallow),"old six-level search misses deep hand");
 TreeWalkBudget normal; Check(Find(chain,chain+10,normal),"bounded deep search finds hand");
 TreeWalkBudget boundary; Check(Find(chain,chain+32,boundary),"node at maximum depth is searched");
 TreeWalkBudget beyond; Check(!Find(chain,chain+33,beyond),"beyond maximum depth is refused");
 TreeWalkBudget empty{0,32}; Check(!Find(chain,chain,empty) && empty.remaining==0,"empty budget never visits");
 TreeWalkBudget one{1,32}; Check(Find(chain,chain,one) && one.remaining==0,"root match consumes one visit");
 TreeWalkBudget oneMiss{1,32}; Check(!Find(chain,chain+1,oneMiss),"one visit cannot reach child");
 TreeWalkBudget nullBudget; Check(!Find(nullptr,chain,nullBudget),"null root refused");
 Node invalid; invalid.valid=false; invalid.children[0]=chain; invalid.count=1;
 TreeWalkBudget badBudget; Check(!Find(&invalid,chain,badBudget),"invalid parent children not read");
 Node root,a,b; root.children[0]=nullptr;root.children[1]=&a;root.children[2]=&b;root.count=3;
 TreeWalkBudget siblings;Check(Find(&root,&b,siblings),"null and nonmatching siblings do not hide later match");
 TreeWalkBudget absent; Check(!Find(&root,chain,absent),"absent target terminates normally");
 TreeWalkBudget shortBudget{3,32};Check(!Find(&root,&b,shortBudget),"holes count toward total work budget");
 Node cycle;cycle.children[0]=&cycle;cycle.children[1]=&cycle;cycle.count=2;
 TreeWalkBudget bounded{50,32}; Check(!Find(&cycle,chain,bounded) && bounded.remaining==0,"cyclic graph has bounded work");
 TreeWalkBudget leafBudget; int childReads=0;
 Check(WalkBoundedTree(&root,leafBudget,valid,[&](Node*){++childReads;return TreeChildren<Node*>{};},
                      [](Node*,unsigned){return true;}) && childReads==0,"early match never reads children");
 TreeWalkBudget brokenView;
 Check(!WalkBoundedTree(&root,brokenView,valid,[](Node*){return TreeChildren<Node*>{nullptr,3};},
                       [](Node*,unsigned){return false;}),"missing array is not dereferenced");
 // Fresh traversals track changes beneath the same root rather than caching failure/pointers.
 TreeWalkBudget before;Check(!Find(&root,chain,before),"initially absent attachment");
 root.children[1]=chain;
 TreeWalkBudget after;Check(Find(&root,chain+10,after),"later attachment under same root becomes searchable");
 root.children[1]=&a;
 TreeWalkBudget detached;Check(!Find(&root,chain,detached),"detached node is no longer a member");
 TreeProbeGate gate;
 Check(!gate.Due(false,&root) && !gate.Due(true,nullptr),"disabled and absent-root probe stays silent");
 Check(gate.Due(true,&root) && !gate.Due(true,&root),"one snapshot per stable root");
 Check(gate.Due(true,&a),"changed root takes new snapshot");
 Check(!gate.Due(false,&a) && gate.Due(true,&a),"off/on re-arms same root");
 Check(!gate.Due(true,nullptr) && gate.Due(true,&a),"missing/restored root re-arms snapshot");
 if(!failures) std::puts("all bounded-tree checks passed");
 return failures?1:0;
}
