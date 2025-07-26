#ifndef __ERROR_DIALOG__
#define __ERROR_DIALOG__

#include "darwinia_window.h"
#include "unicode_string.h"

class ErrorDialog : public DarwiniaWindow
{
  public:
    ErrorDialog()
      : DarwiniaWindow("multiwinia_mainmenu_title") {};
    ErrorDialog(UnicodeString _error);
    void Create() override;
    void Update() override;
    void Render(bool _hasFocus) override;

  protected:
    UnicodeString m_message;
};

#endif
