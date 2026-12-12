#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "BugstarInterface.h"

void CBug::AppendData(void *data, unsigned int size)
{
    char *tmp = new char[m_buff_size + size];
    memset(tmp, 0, m_buff_size + size);
    memcpy(tmp, m_buff, m_buff_size);
    memcpy(tmp + m_buff_size, data, size);

    delete[] (char *)m_buff;

    m_buff_size += size;
    m_buff = tmp;
}

// A field in the bug's buffer: its id, its data's size, then the data
void CBug::SetField(int id, void *data, unsigned int size)
{
    int new_size = size + 2 * sizeof(int);
    char *tmp = new char[new_size];

    memcpy(tmp, &id, sizeof(id));
    memcpy(tmp + sizeof(id), &size, sizeof(size));
    memcpy(tmp + sizeof(id) + sizeof(size), data, size);

    AppendData(tmp, new_size);

    delete[] tmp;
}

void CBug::ClearBugBuffer()
{
    if (m_buff)
    {
        delete[] (char *)m_buff;
        m_buff = NULL;
        m_buff_size = 0;
    }
}

void *CBug::GetMessage()
{
    return m_buff;
}

unsigned int CBug::GetMessageSize()
{
    return m_buff_size;
}

void CBug::SetOwner(const char *val)
{
    SetField(BUG_ASSIGNED_TO, (void *)val, (uint32)strlen(val));
}

void CBug::SetSeverity(const char *val)
{
    SetField(BUG_SEVERITY, (void *)val, (uint32)strlen(val));
}

void CBug::SetSummary(const char *val, ...)
{
    char value[BUGSTAR_FIELD_VALUE_LENGTH];

    va_list argptr;
    va_start(argptr, val);
    vsprintf(value, val, argptr);
    va_end(argptr);

    SetField(BUG_SHORT_DESC, value, (uint32)strlen(value));
}

void CBug::SetProduct(const char *val)
{
    SetField(BUG_PRODUCT, (void *)val, (uint32)strlen(val));
}

void CBug::SetPlatform(unsigned int val)
{
    char value[BUGSTAR_FIELD_VALUE_LENGTH];

    sprintf(value, "%d", val);
    SetField(BUG_REP_PLATFORM, value, (uint32)strlen(value));
}

void CBug::SetVersion(unsigned int val)
{
    char value[BUGSTAR_FIELD_VALUE_LENGTH];

    sprintf(value, "%d", val);
    SetField(BUG_VERSION, value, (uint32)strlen(value));
}

void CBug::SetComponent(unsigned int val)
{
    char value[BUGSTAR_FIELD_VALUE_LENGTH];

    sprintf(value, "%d", val);
    SetField(BUG_COMPONENT, value, (uint32)strlen(value));
}

// A custom field (BUG_CUSTOMFIELDS) starts with its name and data type, each a length and its characters; its data
// follows as AddCustomFieldData's length-prefixed chunks, ended by EndCustomFieldData's zero length
void CBug::BeginField(const char *name, const char *dtype)
{
    int name_len = 0;
    int type_len = 0;
    int offset;

    name_len = (int)strlen(name);
    type_len = (int)strlen(dtype);

    int size = name_len + type_len + 2 * sizeof(int);
    char *tmp = new char[size];

    offset = 0;
    memcpy(tmp + offset, &name_len, sizeof(name_len));
    offset += sizeof(name_len);
    memcpy(tmp + offset, name, name_len);
    offset += name_len;
    memcpy(tmp + offset, &type_len, sizeof(type_len));
    offset += sizeof(type_len);
    memcpy(tmp + offset, dtype, type_len);

    SetField(BUG_CUSTOMFIELDS, tmp, size);

    delete[] tmp;
}

void CBug::EndField()
{
}

void CBug::BeginCustomFieldData()
{
}

void CBug::EndCustomFieldData()
{
    int tmp = 0;

    AppendData(&tmp, sizeof(tmp));
}

void CBug::AddCustomFieldData(void *data, unsigned int size)
{
    char *tmp = new char[size + sizeof(size)];

    memcpy(tmp, &size, sizeof(size));
    memcpy(tmp + sizeof(size), data, size);

    AppendData(tmp, size + sizeof(size));

    delete[] tmp;
}

CBugstarInterface::CBugstarInterface(CBugstarNetwork *network)
{
    m_network = network;
}

CBugstarInterface::~CBugstarInterface()
{
}

// SendMsg and CreateBug in the header's declaration order, after the destructor: SendMsg then waits for SendData, and
// comes out after ~CBug's and the scalar deleting destructor's copies, as the original's 509190 does (#3751)
int CBugstarInterface::SendMsg(unsigned int msg_id, void *data, unsigned int data_size)
{
    m_socket = m_network->Connect(m_port, m_target_ip);
    if (m_socket)
    {
        SendData(&msg_id, sizeof(msg_id));
        SendData(data, data_size);

        m_network->Disconnect(m_socket);
        m_socket = 0;
    }

    return 0;
}

void CBugstarInterface::CreateBug(float x, float y, float z, char *grid, char *owner, void *screen,
                                  unsigned int screen_size)
{
    char tmp[64];  // #4452: room for a coordinate printed with %f

    CBug bug;

    bug.SetOwner(owner);
    bug.SetPlatform(1);
    bug.SetProduct("SA");

    sprintf(tmp, "%f", x);
    bug.BeginField("XCoord", "text");
    bug.BeginCustomFieldData();
    bug.AddCustomFieldData(tmp, (uint32)strlen(tmp));
    bug.EndCustomFieldData();
    bug.EndField();

    sprintf(tmp, "%f", y);
    bug.BeginField("YCoord", "text");
    bug.BeginCustomFieldData();
    bug.AddCustomFieldData(tmp, (uint32)strlen(tmp));
    bug.EndCustomFieldData();
    bug.EndField();

    sprintf(tmp, "%f", z);
    bug.BeginField("ZCoord", "text");
    bug.BeginCustomFieldData();
    bug.AddCustomFieldData(tmp, (uint32)strlen(tmp));
    bug.EndCustomFieldData();
    bug.EndField();

    bug.BeginField("grid", "text");
    bug.BeginCustomFieldData();
    bug.AddCustomFieldData(grid, (uint32)strlen(grid));
    bug.EndCustomFieldData();
    bug.EndField();

    bug.BeginField("ScreenShot", "image");
    bug.BeginCustomFieldData();
    bug.AddCustomFieldData(screen, screen_size);
    bug.EndCustomFieldData();
    bug.EndField();

    SendMsg(MSG_BUG, bug.GetMessage(), bug.GetMessageSize());
}
void CBugstarInterface::Init()
{
}

void CBugstarInterface::Term()
{
}

// Each block goes out as its size, its bytes and a zero word
void CBugstarInterface::SendData(void *data, unsigned int size)
{
    unsigned int zero;

    m_network->SendBytes(m_socket, &size, sizeof(size));
    m_network->SendBytes(m_socket, data, size);

    zero = 0;
    m_network->SendBytes(m_socket, &zero, sizeof(zero));
}

void CBugstarInterface::RecvData(void **data, unsigned int *size)
{
    unsigned int tmp_data = 0;

    m_network->RecvBytes(m_socket, &tmp_data, sizeof(tmp_data));
    if (tmp_data)
    {
        *data = new char[tmp_data];
        *size = tmp_data;

        // original bug: receives into data itself, not the buffer *data points to
        m_network->RecvBytes(m_socket, data, tmp_data);
        // the block should end with a zero word (SendData's); anything else drops it
        m_network->RecvBytes(m_socket, &tmp_data, sizeof(tmp_data));

        if (tmp_data)
        {
            // original bug: scalar delete of the new[] buffer
            delete (char *)*data;
            *data = NULL;
            *size = 0;
        }
    }
}

// A config line is "name: value\n": stores the value of target_ip, target_name, user_name or method
void CBugstarInterface::ParseParameterLine(char *param)
{
    int i = 0;
    char buff[BUGSTAR_CONFIG_LINE_LENGTH];
    int ti = 0;

    printf("%s\n", param);

    while (param[i] != ':')
    {
        buff[i] = param[i];
        i++;
    }
    buff[i] = '\0';
    i++;

    if (!strcmp(buff, "target_ip"))
    {
        while (param[i] == ' ')
            i++;
        while (param[i] != '\n')
        {
            m_target_ip[ti] = param[i];
            i++;
            ti++;
        }
        m_target_ip[ti] = '\0';
    }
    else if (!strcmp(buff, "target_name"))
    {
        while (param[i] == ' ')
            i++;
        while (param[i] != '\n')
        {
            m_target_name[ti] = param[i];
            i++;
            ti++;
        }
        m_target_name[ti] = '\0';
    }
    else if (!strcmp(buff, "user_name"))
    {
        while (param[i] == ' ')
            i++;
        while (param[i] != '\n')
        {
            m_user_name[ti] = param[i];
            i++;
            ti++;
        }
        m_user_name[ti] = '\0';
    }
    else if (!strcmp(buff, "method"))
    {
        while (param[i] == ' ')
            i++;
        while (param[i] != '\n')
        {
            m_method[ti] = param[i];
            i++;
            ti++;
        }
        m_method[ti] = '\0';
    }

    printf("%s\n", param);
}
