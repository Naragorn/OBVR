#pragma once
#include "core/Types.h"

namespace obvr::game {

// Shared traversal for lookup, membership checks, hiding and diagnostics.
// Budget counts attempted nodes, including invalid children, and bounds cycles too.
struct TreeWalkBudget {
 UInt32 remaining = 512;
 UInt32 maxDepth = 32;
};
template<class Node> struct TreeChildren {
 const Node* values = nullptr;
 UInt32 count = 0;
};
template<class Node, class Valid, class Children, class Visitor>
bool WalkBoundedTree(Node node, TreeWalkBudget& budget, const Valid& valid,
                     const Children& children, const Visitor& visit, UInt32 depth=0) {
 if(budget.remaining==0) return false;
 --budget.remaining;
 if(!valid(node)) return false;
 if(visit(node,depth)) return true;
 if(depth>=budget.maxDepth) return false;
 const auto view=children(node);
 if(!view.values) return false;
 for(UInt32 i=0;i<view.count && budget.remaining>0;++i)
  if(WalkBoundedTree(view.values[i],budget,valid,children,visit,depth+1)) return true;
 return false;
}

// Diagnostic re-arming is separate from tree traversal. Toggling the probe off
// or losing the model permits another snapshot of the same root later.
class TreeProbeGate {
public:
 bool Due(bool enabled,const void* root) {
  if(!enabled || !root) { m_root=nullptr; return false; }
  if(root==m_root) return false;
  m_root=root; return true;
 }
private:
 const void* m_root=nullptr;
};

} // namespace obvr::game
