/* Distributed under the Apache License, Version 2.0.
   See accompanying NOTICE file for details.*/
package com.kitware.pulse.cdm.engine;

import com.kitware.pulse.cdm.bind.Events.eEvent;

public interface SEEventHandler
{
  public void handleEvent(eEvent type, boolean active);
}
