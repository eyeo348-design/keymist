#include "keymist/application/ApplicationServices.h"

#include <utility>

namespace keymist::application
{

ApplicationServices::ApplicationServices(Dependencies dependencies)
    : projectSession_(dependencies.applicationVersion,
                      std::move(dependencies.clock)),
      probeService_(std::move(dependencies.probeBackend),
                    dependencies.probeConfig),
      mediaImport_(projectSession_, probeService_),
      timeline_(projectSession_)
{
}

} // namespace keymist::application
