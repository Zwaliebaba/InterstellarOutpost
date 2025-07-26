#ifndef SERVER_TO_CLIENT_LETTER_H
#define SERVER_TO_CLIENT_LETTER_H

#include "directory.h"
#include "vector3.h"
#include "worldobject.h"

#define SERVERTOCLIENTLETTER_BYTESTREAMSIZE	1024

// ****************************************************************************
//  Class ServerToClientLetter
// ****************************************************************************

class ServerToClientLetter
{
  public:
    int m_receiverId;
    bool m_clientDisconnected;
    Directory* m_data;

    ServerToClientLetter()
      : m_receiverId(-1),
        m_clientDisconnected(false),
        m_data(nullptr) {}

    ~ServerToClientLetter() { delete m_data; }

    void AddUpdate(const Directory* _update);
};

#endif
