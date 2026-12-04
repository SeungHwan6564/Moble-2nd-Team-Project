#pragma once
#include <afxstr.h>

struct JobRecipe
{
    CString jobId, productType, recipeId, recipeVersion, startedAt;
    bool active = false;
};
