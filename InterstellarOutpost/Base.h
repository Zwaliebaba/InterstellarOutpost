#pragma once

#include "Deliverance.h"
#include "DisplayDef.h"

#include <cstddef>
#include <iterator>
#include <list>
#include <memory>
#include <utility>

#define TURRET_ROTATION_RATE    360

enum OBJECT_TYPE
{
  OBJ_DROID,		// Droids
  OBJ_STRUCTURE,	// All Buildings
  OBJ_FEATURE,	// Things like roads, trees, bridges, fires
  OBJ_BULLET,		// Comes out of guns, stupid :-)
  OBJ_TARGET,		// for the camera tracking
};

#define BASE_ELEMENTS1(pointerType) \
	OBJECT_TYPE			type;		/* The type of object */ \
	uint32_t				id;			/* ID number of the object */ \
	uint16_t				x,y,z;		/* Object's location */ \
	uint16_t				direction;	/* Object's direction +ve rotation about y axis*/ \
	int16_t				pitch;		/* Object's pitch +ve nose up*/ \
	int16_t				roll		/* Object's roll +ve left up, right down */

#define BASE_ELEMENTS2(pointerType) \
	SCREEN_DISP_DATA	sDisplay;	/* screen coordinate details */ \
	uint8_t				player;		/* Which player the object belongs to */ \
	uint8_t				group;		/* Which group selection is the droid currently in? */ \
	uint8_t				selected;	/* Whether the object is selected */ \
									/* might want this elsewhere */ \
	uint8_t				cluster;	/* Which cluster the object is a member of */ \
	uint8_t				visible[MAX_PLAYERS];	/* Whether object is visible to specific player */	\
	uint32_t				died;		/* When an object was destroyed, if 0 still alive */ \
	uint32_t				lastEmission;	/* when did it last puff out smoke? */ \
	/* Data for fire damage */ \
	bool				inFire;		/* TRUE if the object is in a fire */ \
	uint32_t				burnStart;	/* When the object entered the fire */ \
	uint32_t				burnDamage /* How much damage has been done since the object */ \
									/* entered the fire */

/* Intrusive next-pointer, still used by SIMPLE_OBJECT / PROJECTILE lists */
#define NEXTOBJ(pointerType) \
	pointerType			*psNext	/* Pointer to next object in list */

#define	BASE_ELEMENTS(pointerType)	\
	BASE_ELEMENTS1(pointerType);	\
	BASE_ELEMENTS2(pointerType)

#define SIMPLE_ELEMENTS(pointerType)	\
	BASE_ELEMENTS1(pointerType);		\
	NEXTOBJ(pointerType)

/* The common base for every game object. DROID / STRUCTURE / FEATURE derive
   from this; the virtual destructor lets a unique_ptr<BASE_OBJECT> own and
   correctly destroy any of them (used by the destroyed-objects list). */
struct BASE_OBJECT
{
  BASE_ELEMENTS(BASE_OBJECT);

  BASE_OBJECT() = default;
  virtual ~BASE_OBJECT() = default;
};

struct SIMPLE_OBJECT
{
  SIMPLE_ELEMENTS(SIMPLE_OBJECT);
};

/*
 * ObjectList<T> - owning container for game objects.
 *
 * Backing storage is std::list<std::unique_ptr<T>>, so the list owns its
 * elements (replacing the old intrusive psNext linked list). Iteration
 * yields raw T* non-owning observer pointers, so existing
 * "for (T* p : list)" traversal keeps working unchanged.
 *
 * Ownership crosses the add/detach boundary as a raw pointer: detach()
 * hands a pointer back unowned, addFront() adopts one. This mirrors the
 * old semantics where an object was briefly unlinked while being moved
 * between lists.
 */
template <typename T>
class ObjectList
{
public:
  using Storage = std::list<std::unique_ptr<T>>;

  class iterator
  {
  public:
    using iterator_category = std::forward_iterator_tag;
    using value_type        = T*;
    using difference_type   = std::ptrdiff_t;
    using pointer           = T**;
    using reference         = T*;

    iterator() = default;
    explicit iterator(typename Storage::iterator it) : m_it(it) {}
    T* operator*() const { return m_it->get(); }
    iterator& operator++() { ++m_it; return *this; }
    iterator operator++(int) { iterator tmp = *this; ++m_it; return tmp; }
    bool operator==(const iterator& rhs) const { return m_it == rhs.m_it; }
    bool operator!=(const iterator& rhs) const { return m_it != rhs.m_it; }
    typename Storage::iterator base() const { return m_it; }
  private:
    typename Storage::iterator m_it;
  };

  iterator begin() { return iterator(m_list.begin()); }
  iterator end()   { return iterator(m_list.end()); }

  bool   empty() const { return m_list.empty(); }
  size_t size()  const { return m_list.size(); }
  explicit operator bool() const { return !m_list.empty(); }

  /* The first object, or nullptr when empty. */
  T* front() const { return m_list.empty() ? nullptr : m_list.front().get(); }

  /* Adopt an unowned raw object onto the list. */
  void addFront(T* obj) { m_list.push_front(std::unique_ptr<T>(obj)); }
  void addBack(T* obj)  { m_list.push_back(std::unique_ptr<T>(obj)); }

  /* Adopt an already-owned object (e.g. one moved from another list). */
  void addFront(std::unique_ptr<T> obj) { m_list.push_front(std::move(obj)); }

  /* Unlink obj and hand ownership back to the caller as a raw pointer
     (nobody owns it afterwards). Returns nullptr if not present. */
  T* detach(T* obj)
  {
    for (auto it = m_list.begin(); it != m_list.end(); ++it)
    {
      if (it->get() == obj)
      {
        it->release();
        m_list.erase(it);
        return obj;
      }
    }
    return nullptr;
  }

  /* Unlink obj, keeping ownership in the returned unique_ptr. */
  std::unique_ptr<T> extract(T* obj)
  {
    for (auto it = m_list.begin(); it != m_list.end(); ++it)
    {
      if (it->get() == obj)
      {
        std::unique_ptr<T> owned = std::move(*it);
        m_list.erase(it);
        return owned;
      }
    }
    return nullptr;
  }

  /* Unlink and destroy obj. Returns true if it was present. */
  bool destroy(T* obj)
  {
    for (auto it = m_list.begin(); it != m_list.end(); ++it)
    {
      if (it->get() == obj)
      {
        m_list.erase(it);
        return true;
      }
    }
    return false;
  }

  bool contains(T* obj) const
  {
    for (const auto& up : m_list)
    {
      if (up.get() == obj)
        return true;
    }
    return false;
  }

  void clear()   { m_list.clear(); }
  void reverse() { m_list.reverse(); }

  Storage& storage() { return m_list; }

private:
  Storage m_list;
};

