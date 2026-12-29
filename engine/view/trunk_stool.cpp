#include "view/furniture.h"
#include "view/model_files.h"

namespace beyond {

void add_trunk_stool(Modeller& to, int seed) { ModelFiles::put_wood(to, ModelFiles::kSquareStool, seed); }

}  // namespace beyond
