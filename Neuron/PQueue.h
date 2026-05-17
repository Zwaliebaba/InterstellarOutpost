#pragma once

using QUEUE_CLEAR_FUNC = void(*)(void* psElement);

struct QUEUE_NODE
{
  void* psElement;
  int iPriority;
  struct QUEUE_NODE* psPrev;
  struct QUEUE_NODE* psNext;
};

struct QUEUE
{
  QUEUE_NODE* psFreeNodeList;
  QUEUE_NODE* psNodeQHead;
  QUEUE_NODE* psCurNode;
  int iElementSize;
  int iMaxElements;
  int iFreeNodes;
  int iQueueNodes;

  QUEUE_CLEAR_FUNC pfClearFunc;
};

bool queue_Init(QUEUE** ppQueue, int iMaxElements, int iElementSize, QUEUE_CLEAR_FUNC pfClearFunc);
void queue_Destroy(QUEUE* pQueue);
void queue_Clear(QUEUE* pQueue);

void queue_Enqueue(QUEUE* pQueue, void* psElement, int iPriority);
void* queue_Dequeue(QUEUE* pQueue);
QUEUE_NODE* queue_FindElement(QUEUE* pQueue, void* psElement);
bool queue_RemoveElement(QUEUE* pQueue, void* psElement);
void* queue_GetHead(QUEUE* pQueue);
void* queue_GetNext(QUEUE* pQueue);
bool queue_RemoveCurrent(QUEUE* pQueue);
bool queue_RemoveNode(QUEUE* pQueue, QUEUE_NODE* psNode);
int32_t queue_GetFreeElements(QUEUE* pQueue);
