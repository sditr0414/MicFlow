#define NOMINMAX
#include "../build/release.h"
#define MICFLOW_STUDIO 1
#include "inc.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "pluginterfaces/base/keycodes.h"
using namespace Steinberg;
using namespace Steinberg::Vst;
static const TUID cid=INLINE_UID(0x0E28E919,0xAD704A24,0x8FF664F5,0x5BA1E3C7);
#include "flow_core.h"
#ifdef MICFLOW_VST3
#include "vst.inc"
#else
#include "appController.inc"
#endif
