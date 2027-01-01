#include <stdexcept>

#include "inference/onnx/OnnxSession.hpp"
#include "inference/InferenceCancelled.hpp"


namespace anasa
{
    OnnxSession::OnnxSession(const Ort::Env& environment, const Ort::SessionOptions& options, const std::filesystem::path& model)
        : _session(environment, model.c_str(), options),
          _memory(Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault))
    {}

    std::vector<TensorOutput> OnnxSession::run(const std::vector<TensorInput>& inputs, const std::vector<std::string>& outputNames, std::stop_token stopToken)
    {
        throwIfStopped(stopToken);

        if (outputNames.empty())
            throw std::invalid_argument("Request at least one model output");

        std::vector<Ort::Value> values;
        std::vector<const char*> inputNames;
        values.reserve(inputs.size());
        inputNames.reserve(inputs.size());

        for (const TensorInput& input : inputs)
        {
            values.push_back(makeValue(_memory, input));
            inputNames.push_back(input.name.c_str());
        }

        std::vector<const char*> outputs;
        outputs.reserve(outputNames.size());

        for (const std::string& name : outputNames)
            outputs.push_back(name.c_str());

        Ort::RunOptions runOptions;

        std::stop_callback cancellation(stopToken, [&runOptions]() noexcept
        {
            requestTermination(runOptions);
        });

        try
        {
            std::vector<Ort::Value> results = _session.Run(runOptions, inputNames.data(), values.data(), values.size(), outputs.data(), outputs.size());

            throwIfStopped(stopToken);

            std::vector<TensorOutput> copied;
            copied.reserve(results.size());

            for (std::size_t index = 0; index < results.size(); ++index)
                copied.push_back(copyOutput(outputNames[index], results[index]));

            return copied;
        }
        catch (const Ort::Exception&)
        {
            throwIfStopped(stopToken);
            throw;
        }
    }

    Ort::Value OnnxSession::makeValue(const Ort::MemoryInfo& memory, const TensorInput& input)
    {
        if (input.data == nullptr || input.elementCount != tensorElementCount(input.shape))
            throw std::invalid_argument("Tensor data does not match its shape: " + input.name);

        // ONNX Runtime reads input tensors without writing to them.
        void* data = const_cast<void*>(input.data);

        if (input.type == TensorElementType::Float32)
            return Ort::Value::CreateTensor<float>(memory, static_cast<float*>(data), input.elementCount, input.shape.data(), input.shape.size());

        if (input.type == TensorElementType::Int64)
            return Ort::Value::CreateTensor<std::int64_t>(memory, static_cast<std::int64_t*>(data), input.elementCount, input.shape.data(), input.shape.size());

        throw std::invalid_argument("Unsupported tensor element type: " + input.name);
    }

    TensorOutput OnnxSession::copyOutput(const std::string& name, const Ort::Value& value)
    {
        if (!value.IsTensor())
            throw std::runtime_error("Model output is not a tensor: " + name);

        const Ort::TensorTypeAndShapeInfo info = value.GetTensorTypeAndShapeInfo();

        if (info.GetElementType() != ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT)
            throw std::runtime_error("Model output is not float: " + name);

        TensorOutput output;
        output.name = name;
        output.shape = info.GetShape();

        const float* data = value.GetTensorData<float>();
        output.values.assign(data, data + info.GetElementCount());
        return output;
    }

    void OnnxSession::throwIfStopped(std::stop_token stopToken)
    {
        if (stopToken.stop_requested())
            throw InferenceCancelled();
    }

    void OnnxSession::requestTermination(Ort::RunOptions& options) noexcept
    {
        const OrtApi& api = Ort::GetApi();
        if (OrtStatus* status = api.RunOptionsSetTerminate(options))
            api.ReleaseStatus(status);
    }

} // namespace anasa