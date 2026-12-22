// stadium-skin: validates skin packages as the app stages them (stadium/skin.h, SkinLibrary.stage): every file read
// through a confined source, every role bound, every resource's digest and recipe checked, and the package held to
// its pin when it is a bundled id at its pinned revision. Each package is staged under its folder's name.
//
//   stadium-skin [--budget phone|tablet|desktop] PACKAGE_DIR...
//
// Prints what each package resolved to, or the rejection with every issue in the app's words; exits 1 if any package
// is rejected, 2 for a usage error.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stadium/skin.h"

static int usage(void) {
    fprintf(stderr, "usage: stadium-skin [--budget phone|tablet|desktop] PACKAGE_DIR...\n");
    return 2;
}

int main(int argc, char **argv) {
    const sc_skin_budget *budget = &sc_skin_budget_phone;
    int first = 1;
    if (argc > 2 && strcmp(argv[1], "--budget") == 0) {
        const sc_skin_budget *tiers[] = {&sc_skin_budget_phone, &sc_skin_budget_tablet, &sc_skin_budget_desktop};
        budget = NULL;
        for (int i = 0; i < 3; i++) {
            budget = strcmp(argv[2], tiers[i]->tier) == 0 ? tiers[i] : budget;
        }
        if (!budget) {
            return usage();
        }
        first = 3;
    }
    if (first >= argc) {
        return usage();
    }
    int status = 0;
    for (int a = first; a < argc; a++) {
        sc_skin_source source;
        sc_skin_directory(&source, argv[a]);
        sc_skin_rejection rejection;
        sc_skin *skin = sc_skin_stage(NULL, source.label, budget, &source, &rejection);
        sc_skin_source_free(&source);
        if (!skin) {
            char *why = sc_skin_rejection_describe(&rejection);
            printf("%s\n", why);
            free(why);
            sc_skin_rejection_free(&rejection);
            status = 1;
            continue;
        }
        int person_roles = 0, people = 0, recipes = 0, services = 0;
        for (int r = 0; r < SC_SKIN_ROLES; r++) {
            person_roles += skin->people_count[r] > 0;
            people += skin->people_count[r];
            recipes += skin->has_recipe[r];
            services += skin->services[r] >= 0;
        }
        const sc_skin_pin *pin = sc_skin_pin_for(skin->id);
        char pinned[96];
        if (!pin) {
            snprintf(pinned, sizeof pinned, "not a bundled package");
        } else if (pin->revision == skin->revision) {
            snprintf(pinned, sizeof pinned, "as pinned");
        } else {
            snprintf(pinned, sizeof pinned, "a new revision of a bundled package (pinned at r%d)", pin->revision);
        }
        printf("%s r%lld (%s): resolved, %s; digest %s; %d roles: %d recipes, %d services, %d of people (%d variants); %lld bytes, about %lld "
               "instances (%s)\n",
               skin->id, (long long)skin->revision, skin->name, pinned, skin->digest, SC_SKIN_ROLES, recipes, services, person_roles, people,
               (long long)skin->bytes, (long long)skin->estimated_instances, budget->tier);
        sc_skin_free(skin);
    }
    return status;
}
