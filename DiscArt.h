#ifndef DISC_ART_H
#define DISC_ART_H


#include <GraphicsDefs.h>
#include <Rect.h>

class BView;


// A compact disc: silver with a sheen in two sectors, a faint rainbow, a clear hub ring and a
// dark rim. While shown is more than zero, a translucent wedge in the accent colour sweeps
// clockwise from the top over its face, with a solid band of the same colour round the edge.
// A disc that isn't live is drawn paler. The hole is clear.
void PaintDisc(BView* view, BRect rect, rgb_color accent, float shown, bool live, float phase);


#endif
