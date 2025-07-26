#ifndef INCLUDED_INPUT_FIELD_H
#define INCLUDED_INPUT_FIELD_H

#include "rgb_colour.h"

#include "darwinia_window.h"
#include "networkvalue.h"

// ****************************************************************************
// Class InputField
// ****************************************************************************

// This widget provides an editable text box where the user can type in numbers
// or short strings

class InputField : public BorderlessButton
{
  public:
    UnicodeString m_buf;

    enum
    {
      TypeNowt,
      TypeChar,
      TypeBool,
      TypeInt,
      TypeFloat,
      TypeDouble,
      TypeString,
      TypeUnicodeString
    };

    int m_type;

    NetworkValue* m_value;
    bool m_ownsValue;

    int m_inputBoxWidth;

    DarwiniaButton* m_callback;

    InputField();
    ~InputField() override;

    void Render(int realX, int realY, bool highlighted, bool clicked) override;
    void MouseUp() override;
    void Keypress(int keyCode, bool shift, bool ctrl, bool alt, unsigned char ascii) override;

    // These functions allow you to register a piece of storage with the button, such that
    // the button's value is written back to the storage whenever the user changes the
    // button's value
    void RegisterBool(bool*, float _lowBound = 0.0, float _highBound = 1.0e4);
    void RegisterChar(unsigned char*, float _lowBound = 0.0, float _highBound = 1.0e4);
    void RegisterInt(int*, float _lowBound = 0.0, float _highBound = 1.0e4);
    void RegisterFloat(float*, float _lowBound = 0.0, float _highBound = 1.0e4);
    void RegisterDouble(float* _float, float _lowBound = 0.0, float _highBound = 1.0e4);
    void RegisterString(char*, int _bufSize);
    void RegisterUnicodeString(UnicodeString& _string);
    void RegisterNetworkValue(int _type, NetworkValue* value);

    void SetCallback(DarwiniaButton* button);              // This button will be clicked on Refresh

    void Refresh();	// Updates the display if the registered variable has changed
};

// ****************************************************************************
// Class InputScroller
// ****************************************************************************

class InputScroller : public DarwiniaButton
{
  public:
    InputField* m_inputField;
    float m_change;
    float m_mouseDownStartTime;

    InputScroller();

    void Render(int realX, int realY, bool highlighted, bool clicked) override;
    void MouseDown() override;
    void MouseUp() override;

  protected:
    void CheckInput(int realX, int realY);
};

// ****************************************************************************
// Class ColourWidget
// ****************************************************************************

class ColourWidget : public DarwiniaButton
{
  public:
    DarwiniaButton* m_callback;
    int* m_value;

    ColourWidget();

    void Render(int realX, int realY, bool highlighted, bool clicked) override;
    void MouseUp() override;

    void SetValue(int* value);
    void SetCallback(DarwiniaButton* button);              // This button will be clicked on Refresh
};

// ****************************************************************************
// Class ColourWindow
// ****************************************************************************

class ColourWindow : public DarwiniaWindow
{
  public:
    DarwiniaButton* m_callback;
    int* m_value;

    ColourWindow(char* _name);

    void SetValue(int* value);
    void SetCallback(DarwiniaButton* button);              // This button will be clicked on Refresh

    void Create() override;
    void Render(bool hasFocus) override;
};

#endif
