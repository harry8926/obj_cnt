"""Reproduce the supplied ONNX using Python and onnx 1.17.0. No runtime dependency."""
import hashlib
from pathlib import Path
import sys
import onnx

source = Path(sys.argv[1]).read_bytes()
if hashlib.sha256(source).hexdigest() != '7d8fd1717d9d5bbab6986cd134afb620649c7a394303d55b1e09fc00804cc5c1':
    raise ValueError('Expected the pinned webnn/yolo11n ONNX release')
model = onnx.load_from_string(source)
# Retarget the static grid and attention block to 384x224. Keep all learned weights.
import numpy as np
from onnx import numpy_helper as nh
width, height = 384, 224
grid = []
strides = []
for stride in (8,16,32):
    y,x = np.mgrid[:height//stride,:width//stride]
    grid.append(np.stack([x,y]).reshape(2,-1) + 0.5)
    strides.extend([stride]*x.size)
anchors = np.concatenate(grid,axis=1)[None].astype('float32')
n = len(strides)
for tensor in model.graph.initializer:
    arr = nh.to_array(tensor)
    if arr.shape == (1,2,8400):
        arr = anchors
    elif arr.shape == (1,8400):
        arr = np.array([strides],dtype='float32')
    elif tensor.name.startswith('/model.10/m/m.0/attn/Constant_3_'):
        arr = np.array([1,128,height//32,width//32],dtype='int64')
    elif tensor.name.startswith('/model.10/m/m.0/attn/Constant_output'):
        arr = np.array([1,2,128,height*width//1024],dtype='int64')
    elif tensor.name.startswith('/model.23/dfl/Constant'):
        arr = np.where(arr==8400,n,arr)
    else:
        continue
    tensor.CopyFrom(nh.from_array(arr,tensor.name))
del model.graph.value_info[:]
dims=model.graph.input[0].type.tensor_type.shape.dim
dims[2].dim_value=height
dims[3].dim_value=width
model.graph.output[0].type.tensor_type.shape.dim[2].dim_value=n
# Expose the stride-8 neck tensor alongside the original decoded predictions.
model.graph.output.append(onnx.helper.make_tensor_value_info(
    '/model.16/cv2/act/Mul_output_0', onnx.TensorProto.FLOAT, [1,64,height//8,width//8]))
onnx.checker.check_model(model)
onnx.save(model, str(Path(__file__).resolve().parents[1] / 'third_party/ai/runtime/yolo11n.onnx'))
