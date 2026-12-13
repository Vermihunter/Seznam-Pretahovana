# Compute policy and value loss

## Compute gradients

In a neural build, pass the network output and the matching batch to
`policy_value_loss` from `<training/supervised/policy_value_loss.hpp>`. The policy component
is the mean soft-target cross-entropy over boards. On each board, the network's
move probabilities are normalized over legal holes and weighted by the teacher's
move distribution. The value component is the mean squared error against the
final normalized stone margin. A batch contains at least one pre-move position.

```cpp
auto predictions = network->forward(batch.features);
auto loss = neural::policy_value_loss(predictions, batch);
loss.total.backward();
```

## Weight the loss terms

By default both components have weight 1. To include an L2 penalty, pass
`LossWeights{.policy = 1, .value = 1, .l2 = 0.0001}` and the parameters to
regularize, for example `network->parameters()`. The result exposes each
unweighted scalar and the weighted total. L2 uses the sum of squared parameter
values, including biases if supplied. For CUDA, place the legal mask and both
targets on the prediction device before computing the loss.

[Training index](README.md) · [Documentation index](../README.md)
