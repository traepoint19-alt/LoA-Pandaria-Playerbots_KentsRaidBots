/*
 * Lets another module add its own strategy/action/trigger/value contexts to
 * every bot. This fork builds the context lists per bot (AiObjectContext's
 * constructor), so a module registers a callback once at startup and it runs
 * for each AiObjectContext built after that.
 */

#ifndef PLAYERBOTS_AIOBJECTCONTEXTEXTENSIONS_H
#define PLAYERBOTS_AIOBJECTCONTEXTEXTENSIONS_H

#include "NamedObjectContext.h"

#include <functional>
#include <vector>

class Action;
class Strategy;
class Trigger;
class UntypedValue;

namespace AiObjectContextExtensions
{
    using Extender = std::function<void(NamedObjectContextList<Strategy>&, NamedObjectContextList<Action>&,
                                        NamedObjectContextList<Trigger>&, NamedObjectContextList<UntypedValue>&)>;

    inline std::vector<Extender>& Registry()
    {
        static std::vector<Extender> registry;
        return registry;
    }

    // Call at startup, before bots log in.
    inline void Register(Extender extender) { Registry().push_back(std::move(extender)); }

    inline void Apply(NamedObjectContextList<Strategy>& s, NamedObjectContextList<Action>& a,
                      NamedObjectContextList<Trigger>& t, NamedObjectContextList<UntypedValue>& v)
    {
        for (Extender const& e : Registry())
            e(s, a, t, v);
    }
}

#endif
