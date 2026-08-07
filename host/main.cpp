#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <format>
#include <cstring>
#include <filesystem>
#include <wasmtime.h>

class [[nodiscard]] Status {
public:
    static Status Ok() { return Status(); }
    static Status Error(std::string message) { return Status(std::move(message)); }

    bool ok() const { return message_.empty(); }
    const std::string& message() const { return message_; }

private:
    Status() = default;
    explicit Status(std::string message) : message_(std::move(message)) {}

    std::string message_;
};

class WasmProcessor {
public:
    WasmProcessor() = default;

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

    [[nodiscard]] Status Init() {
        // Create engine configuration
        config_ = wasm_config_new();
        if (!config_) {
            return Status::Error("Failed to create Wasmtime config");
        }
        // Enable component model
        wasmtime_config_wasm_component_model_set(config_, true);

        // Create engine
        engine_ = wasm_engine_new_with_config(config_);
        config_ = nullptr; // Engine takes ownership of config
        if (!engine_) {
            return Status::Error("Failed to create Wasmtime engine");
        }

        // Create store
        store_ = wasmtime_store_new(engine_, this, nullptr);
        if (!store_) {
            return Status::Error("Failed to create Wasmtime store");
        }
        context_ = wasmtime_store_context(store_);

        // Create linker
        linker_ = wasmtime_component_linker_new(engine_);
        if (!linker_) {
            return Status::Error("Failed to create Wasmtime component linker");
        }

        return Status::Ok();
    }

    [[nodiscard]] Status RegisterCallbacks() {
        wasmtime_component_linker_instance_t* root_instance = wasmtime_component_linker_root(linker_);
        if (!root_instance) {
            return Status::Error("Failed to get root instance from linker");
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
                self->OnProgressReported(args[0].of.u32);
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
            return TranslateWasmtimeError(error);
        }

        return Status::Ok();
    }

    [[nodiscard]] Status LoadComponent(const std::filesystem::path& filepath) {
        std::ifstream file(filepath, std::ios::binary | std::ios::ate);
        if (!file) {
            return Status::Error(std::format("Failed to open file: {}", filepath.string()));
        }
        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);
        std::vector<uint8_t> buffer(size);
        if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
            return Status::Error(std::format("Failed to read file: {}", filepath.string()));
        }

        wasmtime_error_t* error = wasmtime_component_new(
            engine_,
            buffer.data(),
            buffer.size(),
            &component_
        );
        if (error) {
            return TranslateWasmtimeError(error);
        }

        return Status::Ok();
    }

    [[nodiscard]] Status Instantiate() {
        wasmtime_error_t* error = wasmtime_component_linker_instantiate(
            linker_,
            context_,
            component_,
            &instance_
        );
        if (error) {
            return TranslateWasmtimeError(error);
        }

        return Status::Ok();
    }

    [[nodiscard]] Status Run(uint32_t total_steps) {
        wasmtime_component_export_index_t* export_index = wasmtime_component_get_export_index(
            component_,
            nullptr,
            "do-work",
            std::strlen("do-work")
        );
        if (!export_index) {
            return Status::Error("Exported function 'do-work' not found in component");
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
            return Status::Error("Failed to retrieve exported function 'do-work' from instance");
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
            return TranslateWasmtimeError(error);
        }

        return Status::Ok();
    }

    void OnProgressReported(uint32_t step) {
        std::cout << std::format("[Host] progress reported: step {}\n", step) << std::flush;
    }

private:
    [[nodiscard]] Status TranslateWasmtimeError(wasmtime_error_t* error) {
        wasm_name_t message;
        wasmtime_error_message(error, &message);
        std::string err_msg(message.data, message.size);
        wasm_byte_vec_delete(&message);
        wasmtime_error_delete(error);
        return Status::Error(std::format("Wasmtime Error: {}", err_msg));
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
    std::filesystem::path component_path = "worker.wasm";
    if (argc > 1) {
        component_path = argv[1];
    }

    std::cout << std::format("Initializing WasmProcessor and loading component '{}'...\n", component_path.string());
    
    WasmProcessor processor;
    
    Status status = processor.Init();
    if (!status.ok()) {
        std::cerr << std::format("Initialization failed: {}\n", status.message());
        return 1;
    }

    status = processor.RegisterCallbacks();
    if (!status.ok()) {
        std::cerr << std::format("Callback registration failed: {}\n", status.message());
        return 1;
    }

    status = processor.LoadComponent(component_path);
    if (!status.ok()) {
        std::cerr << std::format("Loading component failed: {}\n", status.message());
        return 1;
    }

    status = processor.Instantiate();
    if (!status.ok()) {
        std::cerr << std::format("Instantiation failed: {}\n", status.message());
        return 1;
    }
    
    std::cout << "Starting work (5 steps)...\n";
    status = processor.Run(5);
    if (!status.ok()) {
        std::cerr << std::format("Execution failed: {}\n", status.message());
        return 1;
    }
    
    std::cout << "Work completed successfully!\n";
    return 0;
}
