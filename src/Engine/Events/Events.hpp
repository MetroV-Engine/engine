#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>
#include <vector>

/**
 * @file
 * @brief Typed event queues (Events<T>) and their readers (EventReader<T>).
 *
 * An event is a plain value (any copyable type: `struct PlayerDied { ECS::Entity who; };`).
 * Whoever has something to say sends it to the queue of its type; the
 * systems that care read it during their update, in the normal order of the
 * systems. Nothing is called on the spot: no callback, so a frame stays
 * predictable and testable.
 *
 * Delivery rules:
 * - **Lifetime.** The Engine ages every queue at the end of each step(). An
 *   event survives one ageing and is dropped at the second: it is readable
 *   during the frame it is sent in (or the next frame, when it is sent
 *   between two frames, by the platform or the host) and during the frame
 *   after. So a system that runs before the sender still sees the event, one
 *   frame later: no event is lost because of the systems' order.
 * - **No event read twice.** An EventReader keeps the position of the last
 *   event it read; each read() gives only the newer ones, in the order they
 *   were sent. Each reader has its own position: several systems read the
 *   same events independently.
 * - **A reader that slept starts from now.** A reader that did not read
 *   during the previous frame (a new one, or one whose scene was paused or
 *   not on the stack) only reads the events of the current frame: the ones
 *   sent since the last ageing, including those the platform or the host sent
 *   before this step. What happened while it slept is not for it: the Escape
 *   that closed a pause menu does not reopen it in the game below, the click
 *   on "Play" does not reach the level it pushed.
 */
namespace metrov {
    template<typename T>
    class Events;

    /**
     * @brief Events of one read: the events of a queue from a position on,
     *        in the order they were sent.
     *
     * Valid until the queue is aged (end of the step) or cleared; events sent
     * to the queue after the read are not part of it.
     */
    template<typename T>
    class EventRange {
        public:
            class iterator {
                public:
                    using iterator_category = std::forward_iterator_tag;
                    using value_type = T;
                    using difference_type = std::ptrdiff_t;
                    using pointer = const T*;
                    using reference = const T&;

                    iterator() = default;
                    iterator(const Events<T>* events, std::uint64_t id) : _events(events), _id(id) {}

                    reference operator*() const { return _events->byId(_id); }
                    pointer operator->() const { return &_events->byId(_id); }
                    iterator& operator++() { ++_id; return *this; }
                    iterator operator++(int) { iterator before = *this; ++_id; return before; }
                    friend bool operator==(const iterator& a, const iterator& b) { return a._id == b._id; }

                private:
                    const Events<T>* _events = nullptr;
                    std::uint64_t _id = 0;
            };

            EventRange(const Events<T>& events, std::uint64_t begin, std::uint64_t end)
                : _events(&events), _begin(begin), _end(end) {}

            iterator begin() const { return iterator(_events, _begin); }
            iterator end() const { return iterator(_events, _end); }
            [[nodiscard]] std::size_t size() const { return static_cast<std::size_t>(_end - _begin); }
            [[nodiscard]] bool empty() const { return _begin == _end; }

        private:
            const Events<T>* _events;
            std::uint64_t _begin;
            std::uint64_t _end;
    };

    /**
     * @brief The queue of the events of type T: a service of the Engine
     *        (Engine::addEvents<T>()), reached from a system with
     *        getService<Events<T>>(registry).
     *
     * Every event sent gets an id, one more than the previous one; readers
     * use them to know where they stopped.
     */
    template<typename T>
    class Events {
        public:
            /** @brief Adds an event, readable at once. */
            void send(T event) {
                _events.push_back(std::move(event));
            }

            /**
             * @brief Ages the queue: drops the events kept from before the
             *        previous update(), keeps the ones sent since.
             *
             * Called by the Engine at the end of each step(); a test or a
             * host without an Engine calls it once per frame.
             */
            void update() {
                const std::size_t dropped = _currentStart;
                _events.erase(_events.begin(), _events.begin() + static_cast<std::ptrdiff_t>(dropped));
                _firstId += dropped;
                _currentStart = _events.size();
                ++_updates;
            }

            /** @brief Drops every event at once. Readers then find nothing to read. */
            void clear() {
                _firstId += _events.size();
                _events.clear();
                _currentStart = 0;
            }

            /** @brief Number of events kept (sent in this frame and the previous one). */
            [[nodiscard]] std::size_t size() const noexcept { return _events.size(); }
            [[nodiscard]] bool empty() const noexcept { return _events.empty(); }

            /** @brief Id of the oldest event kept (or nextId() when there is none). */
            [[nodiscard]] std::uint64_t firstId() const noexcept { return _firstId; }
            /** @brief Id the next event sent will get. */
            [[nodiscard]] std::uint64_t nextId() const noexcept { return _firstId + _events.size(); }
            /** @brief Id of the first event of the current frame (sent since the last update()). */
            [[nodiscard]] std::uint64_t currentFrameId() const noexcept { return _firstId + _currentStart; }
            /** @brief Number of update() calls so far: the frame the queue is in. */
            [[nodiscard]] std::uint64_t updates() const noexcept { return _updates; }

            /** @brief The event of that id; it must be kept (firstId() <= id < nextId()). */
            [[nodiscard]] const T& byId(std::uint64_t id) const {
                return _events[static_cast<std::size_t>(id - _firstId)];
            }

        private:
            std::vector<T> _events;          // oldest first; the id of _events[i] is _firstId + i
            std::uint64_t _firstId = 0;
            std::size_t _currentStart = 0;   // index of the first event sent since the last update()
            std::uint64_t _updates = 0;
    };

    /**
     * @brief Reads the events of one queue, each event once.
     *
     * Kept by whoever reads (a system as a member, a host): it remembers
     * where it stopped. A new reader, or one that did not read during the
     * previous frame, starts with the events of the current frame; skip()
     * starts it from now instead.
     *
     * A host that reads after Engine::step() (the queues are aged at its end)
     * calls skip() when it creates its reader: otherwise its first read comes
     * after an ageing it did not see, and it only gets the current frame.
     */
    template<typename T>
    class EventReader {
        public:
            /**
             * @brief The events sent since the last read.
             *
             * A reader that did not read during the previous frame (a new one,
             * one whose scene was paused) gets only the events of the current
             * frame (Events::currentFrameId() on). A reader that is ahead of the
             * queue (the queue was replaced by a new one, whose ids start again
             * at 0) reads every event kept.
             */
            EventRange<T> read(const Events<T>& events) {
                std::uint64_t begin = _next;
                if (_next > events.nextId() || _readAt > events.updates()) {
                    begin = events.firstId();   // a replaced queue
                } else if (!_hasRead || _readAt + 1 < events.updates()) {
                    begin = std::max(_next, events.currentFrameId());   // slept: only the current frame
                } else if (_next < events.firstId()) {
                    begin = events.firstId();
                }
                mark(events);
                return EventRange<T>(events, begin, _next);
            }

            /** @brief Marks every event kept as read: the next read() gives only newer ones. */
            void skip(const Events<T>& events) { mark(events); }

        private:
            void mark(const Events<T>& events) {
                _next = events.nextId();
                _readAt = events.updates();
                _hasRead = true;
            }

            std::uint64_t _next = 0;     // id of the first event not read yet
            std::uint64_t _readAt = 0;   // the queue's updates() at the last read
            bool _hasRead = false;
    };
}
