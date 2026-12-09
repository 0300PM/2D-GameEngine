#include "b2d/frontend/markup_parser.hpp"
#include "b2d/frontend/document.hpp"
#include <cstdio>
int main(){
  b2d::Document doc; b2d::MarkupParser p;
  auto r = p.parse(doc, "<game id=\"g\"><panel class=\"panel\"><label id=\"t\">Hi</label></panel></game>");
  std::printf("ok=%d roots=%zu diags=%zu\n", (int)r.ok(), r.roots.size(), r.diagnostics.size());
  for (auto&d : r.diagnostics) std::printf("  diag fatal=%d %s\n", (int)d.fatal, d.message.c_str());
  std::printf("root=%p query=%p nodes=%zu\n", (void*)doc.root(), (void*)doc.query("#t"), doc.nodeCount());
}
