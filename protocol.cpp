#include "protocol.h"
/*
*参数：len负载的长度
*返回： 协议单元内存空间指针
*/


PDU * mkPDU(int len)
{
    int pduLen = sizeof(PDU) + len;
    PDU * pdu = (PDU *)malloc(pduLen);
    if(NULL == pdu)
    {
        exit(EXIT_FAILURE);
    }
    memset(pdu, 0, pduLen);
    pdu->usPDULen = pduLen;
    pdu->usMsgLen = len;
    return pdu;
}

protocol::protocol()
{

}


