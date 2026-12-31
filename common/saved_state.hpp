#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

class SavedStateManager;

// Interface for objects that have settings to be stored in flash
class SavedStateSupplierConsumer {
public:
    virtual ~SavedStateSupplierConsumer();
    virtual std::vector<int32_t> get_saved_state() = 0;
    // Must validate the values: return false (changing nothing) if unacceptable
    virtual bool set_saved_state(const std::vector<int32_t>& state) = 0;
    virtual int32_t get_version() = 0;
    virtual int32_t get_supplier_id() = 0; // Must not be zero

    // Save the state of this object only. That of all the others stays as it was when
    // they were last saved. Returns false on failure, with the reason in error.
    bool save_this_state(const char*& error);

private:
    friend class SavedStateManager;
    SavedStateManager* saved_state_manager_ = nullptr; // Set when added to it
};

// Stores the state of a set of suppliers in flash.
//
// Two copies ("slots") are kept, each with a sequence number and a CRC. A save
// always overwrites the older (or invalid) slot, so if power is lost during a
// save the previous state is still there to be loaded.
//
// Regions are allocated downwards from the end of the flash. To have more than
// one independent store give each a different "region_offset", e.g. the second
// starting at the region_size() of the first.
class SavedStateManager {
public:
    SavedStateManager(uint32_t application_id, size_t max_state_size_words = 1000,
        size_t region_offset = 0);
    virtual ~SavedStateManager();

    // States are loaded in the order in which the suppliers are added
    void add_saved_state_supplier(SavedStateSupplierConsumer* supplier);

    // All return false on failure, with the reason available from last_error()
    bool save_state();                                      // Of all suppliers
    bool save_state_of(SavedStateSupplierConsumer* supplier); // Of only this one
    bool load_state();
    const char* last_error() const { return last_error_; }

    size_t region_size() const { return 2*slot_size_; }

protected:
    // Interrupts are off and code execution is stalled for tens of ms during
    // a save. Override to put the hardware into a safe state beforehand.
    virtual void prepare_for_flash_write();

    // Override to return true if core 1 is running, in which case it must have
    // called flash_safe_execute_core_init(), otherwise the save will fail.
    virtual bool is_core1_running();

private:
    struct FlashWrite {
        uint32_t offset;
        size_t erase_size;
        const uint8_t* data;
        size_t data_size;
    };

    const uint32_t* slot_address(int islot) const;
    bool is_slot_valid(int islot) const;
    int newest_slot() const; // -1 if neither is valid
    static void append_record(std::vector<uint32_t>& slot, SavedStateSupplierConsumer* supplier);
    bool write_slot(std::vector<uint32_t>& slot); // Records must follow space for header
    bool fail(const char* error) { last_error_ = error; return false; }

    static uint32_t calculate_crc(const uint32_t* slot, size_t payload_words);
    static void do_flash_write(void* param);

    uint32_t application_id_;
    size_t slot_size_;    // Size of each slot in bytes (whole flash sectors)
    uint32_t slot_offset_; // Offset of slot zero from the start of flash
    std::vector<SavedStateSupplierConsumer*> suppliers_;
    const char* last_error_ = "";
};
