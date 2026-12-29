// Ported from the legacy mayhemheroes integration: path-string helper of psy::FileInfo.
#include <fuzzer/FuzzedDataProvider.h>
#include <stdint.h>
#include <stddef.h>
#include <string>
#include "utility/FileInfo.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    FuzzedDataProvider provider(data, size);
    std::string str = provider.ConsumeRandomLengthString();

    psy::FileInfo fi(str);
    fi.fullDir();
    fi.fileName();
    fi.fileSuffix();
    fi.fullFileName();
    return 0;
}
