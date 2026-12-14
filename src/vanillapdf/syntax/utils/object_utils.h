#ifndef _OBJECT_UTILS_H
#define _OBJECT_UTILS_H

#include "utils/deferred.h"
#include "utils/exceptions.h"
#include "utils/log.h"
#include "utils/conversion_utils.h"

#include "syntax/objects/object.h"
#include "syntax/objects/null_object.h"
#include "syntax/objects/integer_object.h"
#include "syntax/objects/real_object.h"
#include "syntax/objects/indirect_reference_object.h"
#include "syntax/objects/mixed_array_object.h"
#include "syntax/objects/array_object.h"

#include <map>

namespace vanillapdf {
namespace syntax {

#pragma region ConversionHelper

template <
    typename T,
    bool constructible
>
class ConversionHelperBase {
public:
    static T Get(Object* ptr, bool& result) {
        auto converted = dynamic_cast<typename T::deferred_ptr_type *>(ptr);
        if (nullptr == converted) {
            throw ConversionExceptionFactory<typename T::deferred_ptr_type>::Construct(ptr);
        }

        result = true;
        return T(converted);
    }
};

template <
    typename T
>
class ConversionHelperBase<T, true> {
public:
    static T Get(Object* ptr, bool& result) {
        auto converted = dynamic_cast<typename T::deferred_ptr_type *>(ptr);
        if (nullptr == converted) {
            result = false;
            return T();
        }

        result = true;
        return T(converted);
    }
};

template <typename T>
class ConversionHelper : public ConversionHelperBase<T, std::is_constructible<T>::value> {
};

template <>
class ConversionHelper<NullObjectPtr> {
public:
    static NullObjectPtr Get(Object* ptr, bool& result) {
        auto null_converted = dynamic_cast<NullObject *>(ptr);

        if (null_converted) {
            result = true;
            return NullObjectPtr(null_converted);
        }

        result = false;
        return NullObject::GetInstance();
    }
};

template <>
class ConversionHelper<IntegerObjectPtr> {
public:
    static IntegerObjectPtr Get(Object* ptr, bool& result) {
        auto int_converted = dynamic_cast<IntegerObject *>(ptr);
        auto real_converted = dynamic_cast<RealObject *>(ptr);

        if (int_converted) {
            result = true;
            return IntegerObjectPtr(int_converted);
        }

        if (real_converted) {
            result = true;

            // New instance shares numeric data backend with the original number
            // Means that changing one valua also changes the other
            return make_deferred<IntegerObject>(real_converted->GetNumericBackend());
        }

        result = false;
        return IntegerObjectPtr();
    }
};

template <>
class ConversionHelper<RealObjectPtr> {
public:
    static RealObjectPtr Get(Object* ptr, bool& result) {
        auto int_converted = dynamic_cast<IntegerObject *>(ptr);
        auto real_converted = dynamic_cast<RealObject *>(ptr);

        if (int_converted) {
            result = true;

            // New instance shares numeric data backend with the original number
            // Means that changing one valua also changes the other
            return make_deferred<RealObject>(int_converted->GetNumericBackend());
        }

        if (real_converted) {
            result = true;
            return RealObjectPtr(real_converted);
        }

        result = false;
        return RealObjectPtr();
    }
};

#pragma endregion

#pragma region DereferenceHelper

template <typename T>
class DereferenceHelper {
public:
    static T Get(Object* ptr, std::map<IndirectReferenceId, bool>& visited, bool& result) {
        bool is_ref = (ptr->GetObjectType() == Object::Type::IndirectReference);
        if (!is_ref) {
            return ConversionHelper<T>::Get(ptr, result);
        }

        auto converted = dynamic_cast<IndirectReferenceObject*>(ptr);
        if (nullptr == converted) {
            throw ConversionExceptionFactory<IndirectReferenceObject>::Construct(ptr);
        }

        auto obj_number = converted->GetReferencedObjectNumber();
        auto gen_number = converted->GetReferencedGenerationNumber();
        IndirectReferenceId id(obj_number, gen_number);

        auto found = visited.find(id);
        if (found != visited.end() && found->second) {
            LOG_ERROR_AND_THROW(ConversionException, "Cyclic reference was found for {} {} R", obj_number, gen_number);
        }

        visited[id] = true;

        auto direct = converted->GetReferencedObject();
        auto direct_ptr = direct.get();
        return Get(direct_ptr, visited, result);
    }
};

#pragma endregion

#pragma region ObjectTypeFunctor

template <typename T>
class ObjectTypeFunctor {
public:
    static bool IsType(Object* obj) {
        bool passed = false;
        bool is_ref = (obj->GetObjectType() == Object::Type::IndirectReference);
        if (is_ref) {
            std::map<IndirectReferenceId, bool> visited;
            auto result = DereferenceHelper<T>::Get(obj, visited, passed);
            return passed;
        }

        auto result = ConversionHelper<T>::Get(obj, passed);
        return passed;
    }

    static T Convert(Object* obj) {
        bool passed = false;
        bool is_ref = (obj->GetObjectType() == Object::Type::IndirectReference);
        if (is_ref) {
            std::map<IndirectReferenceId, bool> visited;
            auto result = DereferenceHelper<T>::Get(obj, visited, passed);

            if (!passed) {
                throw ConversionExceptionFactory<T>::Construct(obj);
            }

            return result;
        }

        auto result = ConversionHelper<T>::Get(obj, passed);
        if (!passed) {
            throw ConversionExceptionFactory<T>::Construct(obj);
        }

        return result;
    }
};

template <>
class ObjectTypeFunctor<IndirectReferenceObjectPtr> {
public:
    static bool IsType(Object* ptr) {
        auto converted = dynamic_cast<IndirectReferenceObject*>(ptr);
        return (nullptr != converted);
    }

    static IndirectReferenceObjectPtr Convert(Object* ptr) {
        auto converted = dynamic_cast<IndirectReferenceObject*>(ptr);
        if (nullptr == converted) {
            throw ConversionExceptionFactory<IndirectReferenceObject>::Construct(ptr);
        }

        return IndirectReferenceObjectPtr(converted);
    }
};

// A reference is itself containable, so unlike the general
// conversion this one never resolves indirect references.
template <>
class ObjectTypeFunctor<ContainableObjectPtr> {
public:
    static bool IsType(Object* ptr) {
        auto converted = dynamic_cast<ContainableObject*>(ptr);
        return (nullptr != converted);
    }

    static ContainableObjectPtr Convert(Object* ptr) {

        // A stream is always an indirect object, so only a reference to it can be stored
        if (ptr->GetObjectType() == Object::Type::Stream) {
            LOG_ERROR_AND_THROW(InvalidParameterException, "A stream cannot be stored directly in a container, insert an indirect reference to it");
        }

        auto converted = dynamic_cast<ContainableObject*>(ptr);
        if (nullptr == converted) {
            throw ConversionExceptionFactory<ContainableObject>::Construct(ptr);
        }

        return ContainableObjectPtr(converted);
    }
};

template <typename T>
class ObjectTypeFunctor<ArrayObjectPtr<T>> {
public:
    static bool IsType(Object* obj) {
        bool is_ref = (obj->GetObjectType() == Object::Type::IndirectReference);
        if (is_ref) {
            bool found = false;
            std::map<IndirectReferenceId, bool> visited;
            auto converted = DereferenceHelper<ArrayObjectPtr<T>>::Get(obj, visited, found);
            if (found) {
                return true;
            }
        }

        bool is_array = ObjectTypeFunctor<MixedArrayObjectPtr>::IsType(obj);
        if (!is_array) {
            return false;
        }

        auto mixed = ObjectTypeFunctor<MixedArrayObjectPtr>::Convert(obj);
        for (auto& item : mixed) {
            if (!ObjectTypeFunctor<T>::IsType(item.get())) {
                return false;
            }
        }

        return true;
    }

    static ArrayObjectPtr<T> Convert(Object* obj) {
        bool is_ref = (obj->GetObjectType() == Object::Type::IndirectReference);
        if (is_ref) {
            bool found = false;
            std::map<IndirectReferenceId, bool> visited;
            auto converted = DereferenceHelper<ArrayObjectPtr<T>>::Get(obj, visited, found);
            if (found) {
                return converted;
            }
        }

        auto mixed = ObjectTypeFunctor<MixedArrayObjectPtr>::Convert(obj);
        return ArrayObjectPtr<T>(pdf_new ArrayObject<T>(mixed));
    }
};

#pragma endregion

class ObjectUtils {
public:
    template <
        typename T,
        typename = typename std::enable_if<std::is_base_of<Object, T>::value>::type
    >
        static ObjectPtr GetObjectBase(Deferred<T> obj) {
        auto object_ptr = obj.get();
        return static_cast<Object*>(object_ptr);
    }

    template <typename T>
    static T ConvertTo(ObjectPtr obj) {
        auto object_ptr = obj.get();
        return ObjectTypeFunctor<T>::Convert(object_ptr);
    }

    template <typename T>
    static bool IsType(ObjectPtr obj) {
        auto object_ptr = obj.get();
        return ObjectTypeFunctor<T>::IsType(object_ptr);
    }

    template <
        typename T,
        typename = typename std::enable_if<instantiation_of<Deferred, T>::value ||
        std::is_base_of<Object, typename T::deferred_ptr_type>::value>::type
    >
        static T Clone(const typename T::deferred_ptr_type& obj) {
        // Template requirements
        // T - is instantiation of Deferred
        // T::value_type is derived from Object
        // Object implements clone
        return T(obj.Clone());
    }

    // Replaces every reference in the value with a copy of the referenced object,
    // down to the elements of arrays and the values of dictionaries:
    //
    //   [4 0 R] -> object 4 is the name /ASCIIHexDecode -> [/ASCIIHexDecode]
    //
    // References to streams are kept, a stream is always an indirect object.
    // The value is changed in place, so pass a fresh copy from Clone, never an
    // object of a document. The references are resolved through the file of the
    // value, so call it before the copy is moved to another file with SetFile.
    // Returns the value without the indirection: the copy of the referenced
    // object when the value itself is a reference, otherwise the value.
    //
    // To import objects into another file as new indirect objects, see File::DeepCopyObject.
    static ContainableObjectPtr RemoveIndirection(ContainableObjectPtr value);

private:
    static ContainableObjectPtr RemoveIndirection(ContainableObjectPtr value, std::map<IndirectReferenceId, bool>& visited);
};

} // syntax
} // vanillapdf

#endif /* _OBJECT_UTILS_H */
