#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <format>
#include <stdexcept>
#include <cstring>
#include <wasmtime.h>

class WasmProcessor {
public:
    WasmProcessor() {
        // Create engine configuration
        config_ = wasm_config_new();
        if (!config_) {
            throw std::runtime_error("Failed to create Wasmtime config");
        }
        // Enable component model
        wasmtime_config_wasm_component_model_set(config_, true);

        // Create engine
        engine_ = wasm_engine_new_with_config(config_);
        config_ = nullptr; // Engine takes ownership of config
        if (!engine_) {
            throw std::runtime_error("Failed to create Wasmtime engine");
        }

        // Create store
        store_ = wasmtime_store_new(engine_, this, nullptr);
        if (!store_) {
            throw std::runtime_error("Failed to create Wasmtime store");
        }
        context_ = wasmtime_store_context(store_);

        // Create linker
        linker_ = wasmtime_component_linker_new(engine_);
        if (!linker_) {
            throw std::runtime_error("Failed to create Wasmtime component linker");
        }
    }

    ~WasmProcessor() {
        if (component_) {
            wasmtime_component_delete(component_);
        }
        if (linker_) {
            wasmtime_component_linker_delete(linker_);
        }
        if (store_) {
            wasmtime_store_delete(store_);
        }
        if (engine_) {
            wasm_engine_delete(engine_);
        }
    }

    // Disable copy/move
    WasmProcessor(const WasmProcessor&) = delete;
    WasmProcessor& operator=(const WasmProcessor&) = delete;

    void register_callbacks() {
        wasmtime_component_linker_instance_t* root_instance = wasmtime_component_linker_root(linker_);
        if (!root_instance) {
            throw std::runtime_error("Failed to get root instance from linker");
        }

        auto callback = [](void* env,
                           wasmtime_context_t* context,
                           const wasmtime_component_func_type_t* ty,
                           wasmtime_component_val_t* args,
                           size_t nargs,
                           wasmtime_component_val_t* results,
                           size_t nresults) -> wasmtime_error_t* {
            auto* self = static_cast<WasmProcessor*>(env);
            if (nargs > 0 && args[0].kind == WASMTIME_COMPONENT_U32) {
                self->on_progress_reported(args[0].of.u32);
            }
            return nullptr;
        };

        wasmtime_error_t* error = wasmtime_component_linker_instance_add_func(
            root_instance,
            "report-progress",
            std::strlen("report-progress"),
            callback,
            this,
            nullptr
        );

        wasmtime_component_linker_instance_delete(root_instance);

        if (error) {
            handle_error(error);
        }
    }

    void load_component(const std::string& filepath) {
        std::ifstream file(filepath, std::ios::binary | std::ios::ate);
        if (!file) {
            throw std::runtime_error(std::format("Failed to open file: {}", filepath));
        }
        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);
        std::vector<uint8_t> buffer(size);
        if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
            throw std::runtime_error(std::format("Failed to read file: {}", filepath));
        }

        wasmtime_error_t* error = wasmtime_component_new(
            engine_,
            buffer.data(),
            buffer.size(),
            &component_
        );
        if (error) {
            handle_error(error);
        }
    }

    void instantiate() {
        wasmtime_error_t* error = wasmtime_component_linker_instantiate(
            linker_,
            context_,
            component_,
            &instance_
        );
        if (error) {
            handle_error(error);
        }
    }

    void run(uint32_t total_steps) {
        wasmtime_component_export_index_t* export_index = wasmtime_component_get_export_index(
            component_,
            nullptr,
            "do-work",
            std::strlen("do-work")
        );
        if (!export_index) {
            throw std::runtime_error("Exported function 'do-work' not found in component");
        }

        wasmtime_component_func_t func;
        bool found = wasmtime_component_instance_get_func(
            &instance_,
            context_,
            export_index,
            &func
        );
        wasmtime_component_export_index_delete(export_index);

        if (!found) {
            throw std::runtime_error("Failed to retrieve exported function 'do-work' from instance");
        }

        wasmtime_component_val_t args[1];
        args[0].kind = WASMTIME_COMPONENT_U32;
        args[0].of.u32 = total_steps;

        wasmtime_error_t* error = wasmtime_component_func_call(
            &func,
            context_,
            args,
            1,
            nullptr,
            0
        );
        if (error) {
            handle_error(error);
        }
    }

    void on_progress_reported(uint32_t step) {
        std::cout << std::format("[Host] progress reported: step {}\n", step) << std::flush;
    }

private:
    void handle_error(wasmtime_error_t* error) {
        wasm_name_t message;
        wasmtime_error_message(error, &message);
        std::string err_msg(message.data, message.size);
        wasm_byte_vec_delete(&message);
        wasmtime_error_delete(error);
        throw std::runtime_error(std::format("Wasmtime Error: {}", err_msg));
    }

    wasm_config_t* config_ = nullptr;
    wasm_engine_t* engine_ = nullptr;
    wasmtime_store_t* store_ = nullptr;
    wasmtime_context_t* context_ = nullptr;
    wasmtime_component_linker_t* linker_ = nullptr;
    wasmtime_component_t* component_ = nullptr;
    wasmtime_component_instance_t instance_;
};

int main(int argc, char* argv[]) {
    std::string component_path = "worker.wasm";
    if (argc > 1) {
        component_path = argv[1];
    }

    try {
        std::cout << std::format("Initializing WasmProcessor and loading component '{}'...\n", component_path);
        WasmProcessor processor;
        processor.register_callbacks();
        processor.load_component(component_path);
        processor.instantiate();
        
        std::cout << "Starting work (5 steps)...\n";
        processor.run(5);
        std::cout << "Work completed successfully!\n";
    } catch (const std::exception& e) {
        std::cerr << std::format("Error occurred: {}\n", e.what()) << std::endl;
        return 1;
    }
    return 0;
}
