/* Shared reader for unpacked package manifests. */
#include "xmllite.h"

struct package_manifest_reader { IXmlReader *reader; IStream *stream; HMODULE module; };
HRESULT package_manifest_open(const WCHAR *root, struct package_manifest_reader *reader);
void package_manifest_close(struct package_manifest_reader *reader);
BOOL package_manifest_foundation_namespace(const WCHAR *uri);
