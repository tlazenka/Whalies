/*
 * The units that come along with Demandada. The build has made the headers of those in units.
 */
#include "demandada.h"

#include <string.h>

#include "dos_pas.h"
#include "polygons_pas.h"
#include "sprites_pas.h"
#include "system_pas.h"

const char *demandada_unit(const char *name)
{
	if (!strcmp(name, "system")) return system_pas;
	if (!strcmp(name, "dos")) return dos_pas;
	if (!strcmp(name, "polygons")) return polygons_pas;
	if (!strcmp(name, "sprites")) return sprites_pas;
	return NULL;
}
