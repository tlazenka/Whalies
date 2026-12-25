#define STB_IMAGE_IMPLEMENTATION
/* WhaleKart: Scala Native passes UTF-8 paths, including Windows usernames. */
#define STBI_WINDOWS_UTF8
/* WhaleKart: the headers are in the repository, beside this file. */
#include "stb/stb_image.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb/stb_truetype.h"
